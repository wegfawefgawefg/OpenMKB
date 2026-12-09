#!/usr/bin/env python3
"""OpenMKB's scoreboards: runs played alone, sent in as replays, played again here and ranked only if
they come out as claimed.

Behind nginx's `location /openmkb-boards/` on the room service's VPS (install.py), like Mans In My
House's room browser beside gubsy-roomd. Python's standard library only; SQLite on disk.

A replay is the run's start and the pads of every step (src/world/replay.hpp). The world steps from
inputs alone, so openmkb_replay (built from the same src/world as the game, without a window) plays it
through on the discs, which are on this machine only, and says what it came to. Each build whose
simulation differs (its sim_hash, in the replay) has its own boards, checked by its own openmkb_replay:
VERIFIERS/SIM/openmkb_replay. A replay from a build without one here is turned away.

POST /openmkb-boards/send {"key", "name", "replay": base64}
    key: the install's own random key (kept in its user folder); only its hash is kept here. A name
    belongs to the first key that used it, so nobody else can be you. Answer {"ok", "why", "place",
    "total", "board", "score"}.
GET /openmkb-boards/board?board=B&sim=S&week=0|1&key=K
    each player's best on the board (in the last 7 days with week=1), best first: {"rows": [{place,
    name, score, falls, date, monkey, id, mine}] (the top 10), "own": the asker's row or {}, "total"}.
GET /openmkb-boards/replay?id=N    {"replay": base64}
GET /openmkb-boards/boards?sim=S   {"boards": [{"board", "players"}]}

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
MAGIC = b'OMKBRPL'            # and the format's number, which the checker reads
SIM_AT = len(MAGIC) + 1 + 4   # after the magic and the wire version
SIM_RE = re.compile(r'^[0-9a-f]{16}$')
BOARD_RE = re.compile(r'^[a-z0-9.-]{1,48}$')
KEY_RE = re.compile(r'^[0-9a-f]{32}$')

SCHEMA = '''
create table if not exists runs (
    id integer primary key,
    board text not null,
    sim text not null,
    player text not null,      -- the key's hash
    score integer not null,
    lower integer not null,    -- lower is better
    monkey integer not null,
    falls integer not null default 0, -- a course's, shown by the score
    made integer not null,     -- unix seconds
    replay blob not null
);
create index if not exists runs_board on runs (board, sim, score);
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
        with self.db() as db:
            db.executescript(SCHEMA)
            if 'falls' not in [column['name'] for column in db.execute('pragma table_info(runs)')]:
                db.execute('alter table runs add column falls integer not null default 0')

    def db(self):
        db = sqlite3.connect(self.path, timeout=10)
        db.row_factory = sqlite3.Row
        return db

    def check(self, replay):
        """What openmkb_replay says of it, or None when there's no checker for its build."""
        sim = replay[SIM_AT:SIM_AT + 16].rstrip(b'\0').decode('ascii', 'replace')
        if not SIM_RE.match(sim):
            return {'ok': False, 'why': 'not a replay'}
        tool = os.path.join(self.verifiers, sim, 'openmkb_replay')
        if not os.path.isfile(tool):
            return {'ok': False, 'why': 'this build has no boards yet'}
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

    def send(self, body):
        key, name, text = body.get('key'), clean_name(body.get('name', '')), body.get('replay')
        if not isinstance(key, str) or not KEY_RE.match(key) or not isinstance(text, str):
            return 400, {'ok': False, 'why': 'bad request'}
        try:
            replay = base64.b64decode(text, validate=True)
        except (binascii.Error, ValueError):
            return 400, {'ok': False, 'why': 'bad request'}
        if not replay.startswith(MAGIC):
            return 200, {'ok': False, 'why': 'not a replay'}
        player = key_hash(key)
        # the name is the key's own, or nobody's yet
        with self.lock, self.db() as db:
            owner = db.execute('select player from players where lower(name) = lower(?)', (name,)).fetchone()
            if owner and owner['player'] != player:
                return 200, {'ok': False, 'why': 'The name %s is taken on the boards' % name}
        said = self.check(replay)
        if not said.get('ok'):
            return 200, {'ok': False, 'why': str(said.get('why', 'not taken'))[:80]}
        board, sim, score = said['board'], said['sim'], int(said['result'])
        lower = 1 if said.get('lower_better') else 0
        if not BOARD_RE.match(board):
            return 200, {'ok': False, 'why': 'not a board'}
        now = int(time.time())
        with self.lock, self.db() as db:
            db.execute('insert into players (player, name) values (?, ?) on conflict (player) do update set name = ?',
                       (player, name, name))
            db.execute('insert into runs (board, sim, player, score, lower, monkey, falls, made, replay) '
                       'values (?, ?, ?, ?, ?, ?, ?, ?, ?)',
                       (board, sim, player, score, lower, int(said.get('monkey', 0)), int(said.get('falls', 0)),
                        now, replay))
            self.prune(db, board, sim, player, lower, now)
            rows, own, total = self.ranking(db, board, sim, False, player)
        return 200, {'ok': True, 'why': '', 'board': board, 'score': score, 'place': own.get('place', 0),
                     'total': total}

    @staticmethod
    def prune(db, board, sim, player, lower, now):
        """A player keeps on a board only their best, and their best of the last week."""
        order = 'score asc' if lower else 'score desc'
        keep = set()
        for since in (0, now - WEEK):
            row = db.execute('select id from runs where board = ? and sim = ? and player = ? and made >= ? '
                             'order by %s, made asc limit 1' % order, (board, sim, player, since)).fetchone()
            if row:
                keep.add(row['id'])
        db.execute('delete from runs where board = ? and sim = ? and player = ? and id not in (%s)'
                   % ','.join('?' * len(keep)), (board, sim, player, *keep))

    @staticmethod
    def ranking(db, board, sim, week, player):
        since = int(time.time()) - WEEK if week else 0
        lower = db.execute('select lower from runs where board = ? and sim = ? limit 1', (board, sim)).fetchone()
        order = 'score asc' if (lower and lower['lower']) else 'score desc'
        # each player's best: the first of theirs in the board's order
        runs = db.execute('select runs.id, runs.player, score, monkey, falls, made, players.name from runs '
                          'join players on players.player = runs.player '
                          'where board = ? and sim = ? and made >= ? order by %s, made asc, runs.id asc'
                          % order, (board, sim, since)).fetchall()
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

    def board(self, query):
        board, sim = query.get('board', ''), query.get('sim', '')
        if not BOARD_RE.match(board) or not SIM_RE.match(sim):
            return 400, {'error': 'bad request'}
        key = query.get('key', '')
        player = key_hash(key) if KEY_RE.match(key) else ''
        with self.db() as db:
            rows, own, total = self.ranking(db, board, sim, query.get('week') == '1', player)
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
        sim = query.get('sim', '')
        if not SIM_RE.match(sim):
            return 400, {'error': 'bad request'}
        with self.db() as db:
            found = db.execute('select board, count(distinct player) as players from runs where sim = ? '
                               'group by board order by board', (sim,)).fetchall()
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
    server = ThreadingHTTPServer((args.host, args.port), make_handler(boards))
    print('openmkb-boards on %s:%d' % (args.host, args.port), flush=True)
    server.serve_forever()


if __name__ == '__main__':
    main()
