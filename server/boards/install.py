#!/usr/bin/env python3
"""Install the scoreboards on the VPS: run as root beside server.py and its unit, with the checker built
from this commit (scripts/build.sh --world, then build-world/openmkb_replay, built static so it runs on
the VPS's own libraries) and the two disc images, which stay on that machine and are never served:

    python3 install.py openmkb_replay game1.iso game2.rvz

Copies server.py to /opt/openmkb-boards, the checker to /opt/openmkb-boards/verifiers/STAGE/ (STAGE from
`openmkb_replay --hashes`, the build's stage hash: older checkers stay, each checking its own builds'
runs; a build whose stage play an installed one has needs none), the discs to
/opt/openmkb-boards/discs/ (only when not there yet), installs and starts openmkb-boards.service
(127.0.0.1:8799; its own dynamic user, the database in /var/lib/openmkb-boards), and adds `location
/openmkb-boards/` to the room service's nginx site under roomd's own rate limit, leaving the other
locations as they are: the site is backed up first, checked with `nginx -t`, put back if that fails,
then nginx reloaded (never restarted). roomd isn't touched. Run again with a new build's checker when its
stage hash is new: its runs wait on the service ("submitted, being checked") until then, and are checked
and ranked as it starts. The boards are kept by physics epoch, so no install opens or empties a board.
"""
import json
from pathlib import Path
import shutil
import subprocess
import sys
import time

if len(sys.argv) != 4:
    raise SystemExit('install.py openmkb_replay game1.iso game2.rvz')
checker, disc1, disc2 = (Path(arg).resolve() for arg in sys.argv[1:])
base = Path(__file__).resolve().parent
home = Path('/opt/openmkb-boards')

said = json.loads(subprocess.run([str(checker), '--hashes'], capture_output=True, text=True, check=True).stdout)
stage = said['stage']
if len(stage) != 16 or len(said['sim']) != 16 or int(said['epoch']) < 1:
    raise SystemExit('the checker says %r' % said)
(home / 'verifiers' / stage).mkdir(mode=0o755, parents=True, exist_ok=True)
(home / 'discs').mkdir(mode=0o755, exist_ok=True)
shutil.copy2(base / 'server.py', home / 'server.py')
# beside it, then over it in one step: a check may be running the one there
shutil.copy2(checker, home / 'verifiers' / stage / 'openmkb_replay.new')
(home / 'verifiers' / stage / 'openmkb_replay.new').replace(home / 'verifiers' / stage / 'openmkb_replay')
for disc, name in ((disc1, 'game1.iso'), (disc2, 'game2.rvz')):
    if not (home / 'discs' / name).exists():
        shutil.copy2(disc, home / 'discs' / name)
shutil.copy2(base / 'openmkb-boards.service', '/etc/systemd/system/openmkb-boards.service')
print('checker for stage %s (sim %s, epoch %d)' % (stage, said['sim'], int(said['epoch'])))

# the live site is a file of its own in sites-enabled (not a link), with locations sites-available lacks
site = Path('/etc/nginx/sites-enabled/roomd')
original = site.read_text()
location = '''    location /openmkb-boards/ {
        limit_req zone=room_api burst=40 nodelay;
        limit_req_status 429;
        client_max_body_size 4m;
        proxy_pass http://127.0.0.1:8799;
        proxy_set_header X-Real-IP $remote_addr;
        proxy_read_timeout 70s;
        access_log off;
    }
'''
if 'location /openmkb-boards/' not in original:
    marker = '    location = / { proxy_pass'
    if original.count(marker) != 1:
        raise SystemExit('The nginx site is not the one expected; nothing changed')
    backup = Path('/root') / ('roomd.enabled.pre-openmkb-boards-' + time.strftime('%Y%m%d%H%M%S'))
    backup.write_text(original)
    site.write_text(original.replace(marker, location + marker))
    if subprocess.run(['nginx', '-t']).returncode:
        site.write_text(original)
        raise SystemExit('nginx -t failed; the site is put back as it was')
    print('nginx: added /openmkb-boards/; backup at', backup)

subprocess.run(['systemctl', 'daemon-reload'], check=True)
subprocess.run(['systemctl', 'enable', 'openmkb-boards'], check=True)
subprocess.run(['systemctl', 'restart', 'openmkb-boards'], check=True)
subprocess.run(['systemctl', 'reload', 'nginx'], check=True)
print('openmkb-boards running')
