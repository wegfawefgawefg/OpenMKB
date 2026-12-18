#!/usr/bin/env python3
"""OpenMKB's scoreboards: runs played alone, sent in as replays, played again here and ranked only if
they come out as claimed.

Behind nginx's `location /openmkb-boards/` on the room service's VPS (install.py), like Mans In My
House's room browser beside gubsy-roomd. Python's standard library only; SQLite on disk.

A replay is the run's start and the pads of every step (src/world/replay.hpp). The world steps from
inputs alone, so openmkb_replay (built from the same src/world as the game, without a window) plays it
through on the discs, which are on this machine only, and says what it came to.

Boards are kept by board and physics epoch (src/world/physics_epoch.hpp), never by build: every run
checked under one epoch shares its board for good. Checkers are kept by stage hash, the hash of stage
play alone (cmake/stage_hash.cmake): VERIFIERS/DIR/openmkb_replay, any DIR, each saying its sim, stage
and epoch (`openmkb_replay --hashes`; the 0.1.0 one only says its sim, OLD_CHECKERS has the rest). A run
is checked by a checker of its replay's stage hash (format 4 on) or of its build's sim (older formats).
A run with none here yet is held in `pending` and answered "submitted, being checked"; once its checker
is installed (install.py restarts the service, and every SETTLE_SECONDS the folder is looked at again)
it is checked and ranked as if it had just come, keeping the day it was sent.

POST /openmkb-boards/send {"key", "name", "replay": base64}
    key: the install's own random key (kept in its user folder); only its hash is kept here. A name
    belongs to the first key that used it, so nobody else can be you. Answer {"ok", "why", "place",
    "total", "board", "score"}.
GET /openmkb-boards/board?board=B&epoch=E&week=0|1&key=K   (sim=S instead: builds before epochs)
    each player's best on the board (in the last 7 days with week=1), best first: {"rows": [{place,
    name, score, falls, date, monkey, id, mine}] (the top 10), "own": the asker's row or {}, "total"}.
GET /openmkb-boards/replay?id=N    {"replay": base64}
GET /openmkb-boards/boards?epoch=E (or sim=S)   {"boards": [{"board", "players"}]}

    server.py --disc1 GAME1.iso --disc2 GAME2.rvz --verifiers DIR --db boards.sqlite3
              [--host 127.0.0.1] [--port 8799]
"""
import argparse
import base64
import binascii
import hashlib
import json
import os
import re
import sqlite3
import subprocess
import tempfile
import threading
import time
import urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

PREFIX = '/openmkb-boards'
BODY_MOST = 4 * 1024 * 1024   # an hour of the busiest pads, in base64, fits
NAME_MOST = 16
TOP = 10
WEEK = 7 * 86400
CHECK_SECONDS = 60
SETTLE_SECONDS = 300          # how often held runs look for a checker
PENDING_MOST = 200            # held runs a player can have
MAGIC = b'OMKBRPL'            # and the format's number, which the checker reads
FORMAT_AT = len(MAGIC)
SIM_AT = FORMAT_AT + 1 + 4    # after the magic and the wire version
STAGE_AT = SIM_AT + 16        # format 4 on: the stage hash, then the epoch
SIM_RE = re.compile(r'^[0-9a-f]{16}$')
# checkers from before `--hashes`, by the sim they say: their stage hash (by cmake/stage_hash.cmake's
# rules, worked out from the commit) and epoch. Their runs are moved to it when the database is opened
# the checkers installed before stage hashes (they only answer --sim): their stage hash, all epoch 1.
# 526b2cab5a1d35e5 is 0.1.0 (deployed 2026-12-09); the rest are dev builds' checkers already on the VPS
OLD_CHECKERS = {
    '043968e22b94f1f8': ('571f9550221c7282', 1),
    '12a15132c8e352e3': ('dd36e9a5c4e19192', 1),
    '14e253064a6f092d': ('0204440c62663eec', 1),
    '1e5903499f06ec91': ('73d3ac13b1bf937c', 1),
    '526b2cab5a1d35e5': ('0892f688895d0fd9', 1),
    '67075190bd26d053': ('df2dcf142a8f9ecd', 1),
    '883dac14b17803a5': ('918b49c9daa4d4b1', 1),
    '895e455239b8d9cc': ('460d4816c7838fc0', 1),
    'ae2f7e529f260605': ('93a206dcc2627f06', 1),
    'b27b441e2b6bd868': ('571f9550221c7282', 1),
    'b6d89a881e609659': ('c995eb7530e86fb7', 1),
    'b84f2b5a582b86c0': ('c995eb7530e86fb7', 1),
    'bc239bcc6bd2ece7': ('0892f688895d0fd9', 1),
    'bf31a7f8650085d8': ('14199b8117ac6399', 1),
    'd2edb669273acb17': ('8f1b2a50ffa8c261', 1),
    'fd547a0deba775e8': ('f985758568ca4f8d', 1),
}
BOARD_RE = re.compile(r'^[a-z0-9.-]{1,48}$')
KEY_RE = re.compile(r'^[0-9a-f]{32}$')

SCHEMA = '''
create table if not exists runs (
    id integer primary key,
    board text not null,
    sim text not null,         -- the build that sent it
    player text not null,      -- the key's hash
    score integer not null,
    lower integer not null,    -- lower is better
    monkey integer not null,
    falls integer not null default 0, -- a course's, shown by the score
    made integer not null,     -- unix seconds
    replay blob not null,
    epoch integer not null default 0, -- physics_epoch: the board's; 0 for a run from before epochs not moved
    stage text not null default ''    -- the stage hash of the checker that took it
);
create index if not exists runs_board on runs (board, sim, score);
create table if not exists pending (
    id integer primary key,
    format integer not null,   -- the replay's
    sim text not null,
    stage text not null,       -- '' before format 4
    player text not null,
    made integer not null,     -- when it was sent
    replay blob not null
);
create table if not exists players (
    player text primary key,
    name text not null
);
create unique index if not exists players_name on players (lower(name));
'''


def key_hash(key):
    return hashlib.sha256(('openmkb-boards:' + key).encode()).hexdigest()


def clean_name(name):
    name = ''.join(c for c in str(name) if c.isprintable()).strip()[:NAME_MOST]
    return name or 'Player'


class Boards:
    def __init__(self, path, discs, verifiers):
        self.path = path
        self.discs = discs
        self.verifiers = verifiers
        self.lock = threading.Lock()                  # the database, one writer
        self.checking = threading.BoundedSemaphore(2)  # replays played at once
        self.checkers = {}  # tool path -> {'sim', 'stage', 'epoch', 'stamp'}
        with self.db() as db:
            db.executescript(SCHEMA)
            columns = [column['name'] for column in db.execute('pragma table_info(runs)')]
            if 'falls' not in columns:
                db.execute('alter table runs add column falls integer not null default 0')
            if 'epoch' not in columns:
                # boards were kept by sim: each run of a known old checker goes to its epoch's board
                db.execute('alter table runs add column epoch integer not null default 0')
                db.execute("alter table runs add column stage text not null default ''")
                for sim, (stage, epoch) in sorted(OLD_CHECKERS.items()):
                    moved = db.execute('update runs set epoch = ?, stage = ? where sim = ? and epoch = 0',
                                       (epoch, stage, sim)).rowcount
                    print('migration: %d runs of sim %s are now epoch %d runs (stage %s)' % (moved, sim, epoch, stage),
                          flush=True)
                left = db.execute('select count(*) from runs where epoch = 0').fetchone()[0]
                print('migration: %d runs of other sims are on no board' % left, flush=True)
            db.execute('create index if not exists runs_epoch on runs (board, epoch, score)')
            db.execute('create index if not exists pending_build on pending (stage, sim)')

    def db(self):
        db = sqlite3.connect(self.path, timeout=10)
        db.row_factory = sqlite3.Row
        return db

    @staticmethod
    def ask_checker(tool):
        """What a checker says it is: {'sim', 'stage', 'epoch'}, or None."""
        try:
            said = json.loads(subprocess.run([tool, '--hashes'], capture_output=True, timeout=10, text=True).stdout)
            if SIM_RE.match(said['sim']) and SIM_RE.match(said['stage']) and int(said['epoch']) > 0:
                return {'sim': said['sim'], 'stage': said['stage'], 'epoch': int(said['epoch'])}
        except (ValueError, KeyError, TypeError, OSError, subprocess.TimeoutExpired):
            pass
        try:
            sim = subprocess.run([tool, '--sim'], capture_output=True, timeout=10, text=True).stdout.strip()
        except (OSError, subprocess.TimeoutExpired):
            return None
        if sim in OLD_CHECKERS:
            return {'sim': sim, 'stage': OLD_CHECKERS[sim][0], 'epoch': OLD_CHECKERS[sim][1]}
        print('checkers: %s says neither its stage hash nor a sim known here' % tool, flush=True)
        return None

    def scan(self):
        """The checkers in VERIFIERS/*/openmkb_replay, each asked once (again if it is replaced)."""
        found = {}
        names = sorted(os.listdir(self.verifiers)) if os.path.isdir(self.verifiers) else []
        for name in names:
            tool = os.path.join(self.verifiers, name, 'openmkb_replay')
            if not os.path.isfile(tool):
                continue
            stamp = os.stat(tool).st_mtime_ns
            known = self.checkers.get(tool)
            if not known or known['stamp'] != stamp:
                known = self.ask_checker(tool)
                if not known:
                    continue
                known['stamp'] = stamp
                print('checkers: %s is sim %s, stage %s, epoch %d' % (tool, known['sim'], known['stage'],
                                                                       known['epoch']), flush=True)
            found[tool] = known
        self.checkers = found

    def checker_for(self, form, sim, stage):
        """(tool, its hashes) for a replay: its own build's, else one with its stage play (format 4 on)."""
        checkers = sorted(self.checkers.items())
        for tool, known in checkers:
            if known['sim'] == sim:
                return tool, known
        for tool, known in checkers:
            if form >= 4 and known['stage'] == stage:
                return tool, known
        return None, None

    def check(self, tool, replay):
        """What openmkb_replay says of it."""
        with self.checking, tempfile.NamedTemporaryFile(suffix='.rpl') as file:
            file.write(replay)
            file.flush()
            try:
                done = subprocess.run([tool, self.discs[0], self.discs[1], file.name], capture_output=True,
                                      timeout=CHECK_SECONDS, text=True)
            except subprocess.TimeoutExpired:
                return {'ok': False, 'why': 'took too long to play'}
        try:
            said = json.loads(done.stdout.strip().splitlines()[-1])
        except (ValueError, IndexError):
            return {'ok': False, 'why': 'could not be played here'}
        return said if isinstance(said, dict) else {'ok': False, 'why': 'could not be played here'}

    @staticmethod
    def build_of(replay):
        """(format, sim, stage) from a replay's head, or None."""
        if len(replay) < STAGE_AT + 16 or not replay.startswith(MAGIC):
            return None
        form = replay[FORMAT_AT]
        sim = replay[SIM_AT:SIM_AT + 16].decode('ascii', 'replace')
        stage = replay[STAGE_AT:STAGE_AT + 16].decode('ascii', 'replace') if form >= 4 else ''
        if not SIM_RE.match(sim) or (form >= 4 and not SIM_RE.match(stage)):
            return None
        return form, sim, stage

    def record(self, db, said, known, sim, player, made, replay):
        """A checked run onto its epoch's board: (its place, the board's total), or None if it isn't one."""
        board, score = said.get('board', ''), int(said.get('result', 0))
        if not isinstance(board, str) or not BOARD_RE.match(board):
            return None
        lower = 1 if said.get('lower_better') else 0
        epoch = known['epoch']
        db.execute('insert into runs (board, sim, player, score, lower, monkey, falls, made, replay, epoch, stage) '
                   'values (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)',
                   (board, sim, player, score, lower, int(said.get('monkey', 0)), int(said.get('falls', 0)),
                    made, replay, epoch, known['stage']))
        self.prune(db, board, epoch, player, lower, int(time.time()))
        rows, own, total = self.ranking(db, board, epoch, False, player)
        return own.get('place', 0), total

    def settle(self):
        """Checks the held runs whose checker is here now: ranked if they stand up, let go if not."""
        self.scan()
        with self.db() as db:
            held = db.execute('select id, format, sim, stage from pending order by id').fetchall()
        for row in held:
            tool, known = self.checker_for(row['format'], row['sim'], row['stage'])
            if not tool:
                continue
            with self.db() as db:
                run = db.execute('select player, made, replay from pending where id = ?', (row['id'],)).fetchone()
            if not run:
                continue
            said = self.check(tool, run['replay'])
            with self.lock, self.db() as db:
                db.execute('delete from pending where id = ?', (row['id'],))
                placed = self.record(db, said, known, row['sim'], run['player'], run['made'], run['replay']) \
                    if said.get('ok') else None
            print('pending: run %d %s' % (row['id'], 'ranked %s' % said.get('board') if placed else
                                          'let go: %s' % str(said.get('why', 'not a board'))[:80]), flush=True)

    def settle_always(self):
        while True:
            try:
                self.settle()
            except Exception as error:  # a bad moment mustn't stop the held runs for good
                print('pending: %r' % error, flush=True)
            time.sleep(SETTLE_SECONDS)

    def send(self, body):
        key, name, text = body.get('key'), clean_name(body.get('name', '')), body.get('replay')
        if not isinstance(key, str) or not KEY_RE.match(key) or not isinstance(text, str):
            return 400, {'ok': False, 'why': 'bad request'}
        try:
            replay = base64.b64decode(text, validate=True)
        except (binascii.Error, ValueError):
            return 400, {'ok': False, 'why': 'bad request'}
        build = self.build_of(replay)
        if not build:
            return 200, {'ok': False, 'why': 'not a replay'}
        form, sim, stage = build
        player = key_hash(key)
        # the name is the key's own, or nobody's yet
        with self.lock, self.db() as db:
            owner = db.execute('select player from players where lower(name) = lower(?)', (name,)).fetchone()
            if owner and owner['player'] != player:
                return 200, {'ok': False, 'why': 'The name %s is taken on the boards' % name}
        tool, known = self.checker_for(form, sim, stage)
        if not tool:
            self.scan()
            tool, known = self.checker_for(form, sim, stage)
        now = int(time.time())
        if not tool:
            # its build's checker isn't installed yet: held, and checked once it is
            with self.lock, self.db() as db:
                db.execute('insert into players (player, name) values (?, ?) on conflict (player) do update set name = ?',
                           (player, name, name))
                db.execute('insert into pending (format, sim, stage, player, made, replay) values (?, ?, ?, ?, ?, ?)',
                           (form, sim, stage, player, now, replay))
                db.execute('delete from pending where player = ? and id not in (select id from pending where player = ? '
                           'order by id desc limit ?)', (player, player, PENDING_MOST))
            return 200, {'ok': True, 'pending': True, 'why': 'submitted, being checked', 'board': '', 'score': 0,
                         'place': 0, 'total': 0}
        said = self.check(tool, replay)
        if not said.get('ok'):
            return 200, {'ok': False, 'why': str(said.get('why', 'not taken'))[:80]}
        with self.lock, self.db() as db:
            db.execute('insert into players (player, name) values (?, ?) on conflict (player) do update set name = ?',
                       (player, name, name))
            placed = self.record(db, said, known, sim, player, now, replay)
        if not placed:
            return 200, {'ok': False, 'why': 'not a board'}
        return 200, {'ok': True, 'why': '', 'board': said['board'], 'score': int(said['result']), 'place': placed[0],
                     'total': placed[1]}

    @staticmethod
    def prune(db, board, epoch, player, lower, now):
        """A player keeps on a board only their best, and their best of the last week."""
        order = 'score asc' if lower else 'score desc'
        keep = set()
        for since in (0, now - WEEK):
            row = db.execute('select id from runs where board = ? and epoch = ? and player = ? and made >= ? '
                             'order by %s, made asc limit 1' % order, (board, epoch, player, since)).fetchone()
            if row:
                keep.add(row['id'])
        db.execute('delete from runs where board = ? and epoch = ? and player = ? and id not in (%s)'
                   % ','.join('?' * len(keep)), (board, epoch, player, *keep))

    @staticmethod
    def ranking(db, board, epoch, week, player):
        since = int(time.time()) - WEEK if week else 0
        lower = db.execute('select lower from runs where board = ? and epoch = ? limit 1', (board, epoch)).fetchone()
        order = 'score asc' if (lower and lower['lower']) else 'score desc'
        # each player's best: the first of theirs in the board's order
        runs = db.execute('select runs.id, runs.player, score, monkey, falls, made, players.name from runs '
                          'join players on players.player = runs.player '
                          'where board = ? and epoch = ? and made >= ? order by %s, made asc, runs.id asc'
                          % order, (board, epoch, since)).fetchall()
        seen, rows, own = set(), [], {}
        for run in runs:
            if run['player'] in seen:
                continue
            seen.add(run['player'])
            row = {'place': len(seen), 'name': run['name'], 'score': run['score'], 'monkey': run['monkey'],
                   'falls': run['falls'],
                   'date': time.strftime('%Y-%m-%d', time.gmtime(run['made'])), 'id': run['id'],
                   'mine': run['player'] == player}
            if len(rows) < TOP:
                rows.append(row)
            if row['mine']:
                own = row
        return rows, own, len(seen)

    def epoch_of(self, query):
        """The epoch asked for: epoch=E, or a build's sim=S (builds before epochs ask by sim), or None."""
        if 'epoch' in query:
            return int(query['epoch']) if query['epoch'].isdigit() and 0 < int(query['epoch']) < 1000 else None
        sim = query.get('sim', '')
        for known in list(self.checkers.values()):
            if known['sim'] == sim:
                return known['epoch']
        return OLD_CHECKERS[sim][1] if sim in OLD_CHECKERS else None

    def board(self, query):
        board, epoch = query.get('board', ''), self.epoch_of(query)
        if not BOARD_RE.match(board) or epoch is None:
            return 400, {'error': 'bad request'}
        key = query.get('key', '')
        player = key_hash(key) if KEY_RE.match(key) else ''
        with self.db() as db:
            rows, own, total = self.ranking(db, board, epoch, query.get('week') == '1', player)
        return 200, {'rows': rows, 'own': own, 'total': total}

    def replay(self, query):
        try:
            run_id = int(query.get('id', ''))
        except ValueError:
            return 400, {'error': 'bad request'}
        with self.db() as db:
            row = db.execute('select replay from runs where id = ?', (run_id,)).fetchone()
        if not row:
            return 404, {'error': 'no such run'}
        return 200, {'replay': base64.b64encode(row['replay']).decode('ascii')}

    def boards(self, query):
        epoch = self.epoch_of(query)
        if epoch is None:
            return 400, {'error': 'bad request'}
        with self.db() as db:
            found = db.execute('select board, count(distinct player) as players from runs where epoch = ? '
                               'group by board order by board', (epoch,)).fetchall()
        return 200, {'boards': [{'board': row['board'], 'players': row['players']} for row in found]}


def make_handler(boards):
    class Handler(BaseHTTPRequestHandler):
        def answer(self, status, body):
            data = json.dumps(body).encode()
            self.send_response(status)
            self.send_header('Content-Type', 'application/json')
            self.send_header('Content-Length', str(len(data)))
            self.end_headers()
            self.wfile.write(data)

        def route(self):
            url = urllib.parse.urlsplit(self.path)
            path = url.path[len(PREFIX):] if url.path.startswith(PREFIX + '/') else ''
            query = {k: v[0] for k, v in urllib.parse.parse_qs(url.query).items()}
            return path, query

        def do_GET(self):
            path, query = self.route()
            pages = {'/board': boards.board, '/replay': boards.replay, '/boards': boards.boards}
            if path not in pages:
                return self.answer(404, {'error': 'not here'})
            self.answer(*pages[path](query))

        def do_POST(self):
            path, _ = self.route()
            if path != '/send':
                return self.answer(404, {'error': 'not here'})
            length = int(self.headers.get('Content-Length') or 0)
            if length <= 0 or length > BODY_MOST:
                return self.answer(413, {'ok': False, 'why': 'too big'})
            try:
                body = json.loads(self.rfile.read(length))
            except ValueError:
                return self.answer(400, {'ok': False, 'why': 'bad request'})
            if not isinstance(body, dict):
                return self.answer(400, {'ok': False, 'why': 'bad request'})
            self.answer(*boards.send(body))

        def log_message(self, format, *args):
            pass

    return Handler


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--host', default='127.0.0.1')
    parser.add_argument('--port', type=int, default=8799)
    parser.add_argument('--disc1', required=True)
    parser.add_argument('--disc2', required=True)
    parser.add_argument('--verifiers', required=True)
    parser.add_argument('--db', required=True)
    args = parser.parse_args()
    boards = Boards(args.db, (args.disc1, args.disc2), args.verifiers)
    boards.scan()
    threading.Thread(target=boards.settle_always, daemon=True).start()
    server = ThreadingHTTPServer((args.host, args.port), make_handler(boards))
    print('openmkb-boards on %s:%d' % (args.host, args.port), flush=True)
    server.serve_forever()


if __name__ == '__main__':
    main()
