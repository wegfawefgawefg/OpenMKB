#!/usr/bin/env python3
"""Install the scoreboards on the VPS: run as root beside server.py and its unit, with the checker built
from this commit (scripts/build.sh --world, then build-world/openmkb_replay, built static so it runs on
the VPS's own libraries) and the two disc images, which stay on that machine and are never served:

    python3 install.py openmkb_replay game1.iso game2.rvz

Copies server.py to /opt/openmkb-boards, the checker to /opt/openmkb-boards/verifiers/SIM/ (SIM from
`openmkb_replay --sim`: older builds' checkers stay, so their boards go on), the discs to
/opt/openmkb-boards/discs/ (only when not there yet), installs and starts openmkb-boards.service
(127.0.0.1:8799; its own dynamic user, the database in /var/lib/openmkb-boards), and adds `location
/openmkb-boards/` to the room service's nginx site under roomd's own rate limit, leaving the other
locations as they are: the site is backed up first, checked with `nginx -t`, put back if that fails,
then nginx reloaded (never restarted). roomd isn't touched. Run again with a new build's checker to
open its boards.
"""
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

sim = subprocess.run([str(checker), '--sim'], capture_output=True, text=True, check=True).stdout.strip()
if len(sim) != 16:
    raise SystemExit('the checker says its sim is %r' % sim)
(home / 'verifiers' / sim).mkdir(mode=0o755, parents=True, exist_ok=True)
(home / 'discs').mkdir(mode=0o755, exist_ok=True)
shutil.copy2(base / 'server.py', home / 'server.py')
shutil.copy2(checker, home / 'verifiers' / sim / 'openmkb_replay')
for disc, name in ((disc1, 'game1.iso'), (disc2, 'game2.rvz')):
    if not (home / 'discs' / name).exists():
        shutil.copy2(disc, home / 'discs' / name)
shutil.copy2(base / 'openmkb-boards.service', '/etc/systemd/system/openmkb-boards.service')
print('checker for sim', sim)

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
