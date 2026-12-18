# Netcode: host-authoritative state sync

Owner, 2026-12-08: replace lockstep and rollback with the usual model, carefully: the multiplayer code must have no desyncs
and never lock up, in gates or anywhere else. This file is the design. Where the code
differs, the code is wrong or this file is out of date; fix one of them.

## The model

- **The host's World is the truth.** The host steps World at 60 Hz with the newest input it has from each player.
  It never waits for anyone: a player whose input hasn't arrived keeps their last input (and after a while, a let-go
  pad). The host's clock is its own; nothing anyone else does can slow it.
- **Clients send inputs**, every step, unreliably over UDP, each packet carrying the last several inputs with their
  sequence numbers so a lost packet costs nothing. Commands (join, leave, menu picks, rules, votes) go on a small
  reliable channel: sequence numbers, acks, resends, applied once and in order.
- **The host sends snapshots**: its World, as a delta against the newest snapshot the client has acked (XOR then
  compress), at up to 60 Hz, never more than the client's budget. Each snapshot carries the tick, the last input
  sequence the host used for each of that client's players, and a hash of the full World. A full snapshot (a
  keyframe) goes out on join, when a client asks, and when an ack is too old to delta against.
- **Clients predict.** A client shows the newest snapshot stepped forward to now: its own players with their own
  inputs the host hasn't used yet, everyone else with their last known input. Re-stepping a handful of ticks of World
  is cheap. When a new snapshot arrives, prediction starts again from it. What's drawn is smoothed: the difference
  between the old prediction and the new one is faded out over a few frames for other players' balls, and for your
  own ball only if it's small (a big one snaps, so the truth is never hidden for long).
- **Your own controls never wait.** Pressing the stick moves your ball on the next frame on your machine, whatever
  the ping.
- **Sounds and effects** follow cues. A cue from prediction is played once; when the snapshot that confirms it comes,
  it isn't played again (cues carry the tick and player and are remembered for a second). A predicted cue that the
  host never confirms is simply left; no undo.

## What never happens

- **No gates.** Nothing anywhere waits for another machine to step. The host steps on its own clock; a client steps
  its prediction on its own clock. The only waits are joining (until the first keyframe) and they have a timeout,
  a cancel, and words on screen.
- **No permanent desync.** A client's World is the host's snapshot plus its own prediction, so it can't drift away:
  every snapshot replaces it. If a delta can't be applied (the base is missing, the hash after applying doesn't
  match), the client asks for a keyframe and keeps showing its last good prediction until it comes.
- **No soft-locks.** Every state with a "waiting for" has a timeout and a way out: a silent client is dropped by the
  host after a few seconds (its players leave the World as by a leave command); a silent host ends the party on
  clients with "The host stopped answering." and back to the menus; a leader who leaves hands the lead on (World
  already does this). Menus, results screens, votes and turns never wait on someone who is gone or idle.
- **No trust in strangers' bytes.** Snapshots are checked with world_is_sound after applying, before use; packets are
  bounds-checked (as src/net does now). Inputs and commands from clients are range checked on the host.

## Cross-platform floats

The host's World is the truth, so clients on other platforms only mispredict a little and are corrected. Desync
across Windows, Mac and Linux stops being a worry online. The sim stays deterministic on one machine for replays,
quick retry, and the leaderboards' replay check.

Two hashes say what a build simulates (cmake/world.cmake). `sim_hash` covers all of src/math, disc, formats, stage
and world: two machines in a party must have the same one (with net_wire_version and sizeof(World)). `stage_hash`
covers stage play only (cmake/stage_files.cmake): replays and the leaderboards' checkers go by it, so a menu or
Story change doesn't orphan anyone's replays. The boards themselves go by `physics_epoch`
(src/world/physics_epoch.hpp), which only the owner bumps (docs/backlog.md, Scoreboards).

## What stays from today

Rooms, codes, the room list, NAT traversal and relay (rooms*, traversal*, socket*), World transfer in chunks
(transfer.cpp, now the keyframe), the wire's readers and writers, world_is_sound. What goes: lockstep.cpp's frames
and rollback.cpp's settled-world rollback, input delay, the hash votes.

## Budgets

- 8 players on a course: under 30 KB/s down per client, the host's upload under 250 KB/s.
- A client 150 ms from the host with 5% loss and 30 ms jitter: own ball always instant; others smooth.
- A host never spends more than 2 ms a frame on the network at 8 players.

## How it's checked

`tools/netsoak` (not part of the game's build): host and clients in one process over a fake network with latency,
jitter, loss, reordering, duplication and bandwidth caps; scripted and random inputs; joins and leaves at every
phase (menus, ready, play, goal, results, every party game, Rush votes, turns), the leader leaving, the host leaving.
It fails on: the host's step stalling, a client not converging to the host's hash within a second of good network,
a soft-lock (a player unable to get back to playing or the menus), memory growing. Plus real two- and four-process
runs on loopback.

## As built (2026-12-08)

The files: `session.cpp` (opening, closing, the machines, the per-frame upkeep), `session_wire.cpp` (hello, welcome,
refuse, bye), `host.cpp` (inputs and commands in, the host's step), `client.cpp` (inputs out, the guess, cues, easing),
`transfer.cpp` (snapshots both ways), `relevance.cpp` (which balls a snapshot carries), `pack.cpp` (XOR, zero runs,
zstd). main.cpp calls `session_update`, then
`session_step` per fixed step, then `session_seen` for what to draw and play.

- **Inputs.** Every client step sends its newest 12 inputs (pads only, each against the one before), the newest
  snapshot tick it holds, its keyframe ask, the acks of a big snapshot coming in, and its commands not yet in the
  world. The host keeps the last 64 by number and takes one a step; past 8 waiting it takes two (the newest stick,
  every button held in either), past 30 all but 3. With none new it holds the last; after half a second of nothing it
  lets go. So jitter fills a small buffer and stays there, instead of the host skipping and repeating.
- **Commands** are numbered, resent in every inputs packet until a snapshot says they're in the world, taken in order
  at most one a seat a step, and only once the host has stepped with the input they were made with. A client steps
  its own commands into its guess at that input, so a menu pick shows at once.
- **Snapshots.** At most one a step to each client, while its budget (24 KB/s, an eighth of a second's burst) lasts.
  Each is the world XORed with the newest one the client said it holds (the host keeps its last 128 worlds, the
  client its last 128 snapshots), then (zero run, literal run, bytes) with varint lengths; with the cues since that
  base (up to 40) in front, a hash of the whole world, the client's last input used and its commands applied
  through. Up to six pieces of 1100 bytes go loose (a lost piece loses that one snapshot; the next replaces it).
  More go as a big snapshot: kept, resent a piece at a time when its ack is overdue (a round trip and a bit), acked by
  the first missing piece and a mask of the 32 after it; no loose ones while one is on its way; its world is kept to
  delta against once it lands. A keyframe is the same thing against nothing.
- **Balls by relevance** (wire 24). With multi ball 60-80 balls change every step, about 130 bytes each, more than
  the budget carries ten times a second. A snapshot aims at a ninth of the budget (before zstd): the whole world
  except the balls it has no room for, which stay as the client last had them, from an older tick. The client's
  own balls always come, and any ball whose course changed (in or out of play, its player, state, goal, fall);
  the rest by age times nearness (16 within 15 units of one of the client's balls, 4 within 45), and none older
  than 150 ticks. The snapshot carries each ball's age, so the host rebuilds what the client holds at its ack (its
  world then, each ball from the host's 256 ticks of balls kept apart) and the hash is of that world. A ball whose
  old tick is gone comes whole (age 255, against nothing). A client steps a stale ball on from where it was: far
  balls are drawn a little behind, then eased.
- **zstd**: the packed delta goes through zstd (level 1) when that is smaller; a byte says which. A quarter off a
  delta of balls (float mantissas are noise), half off a keyframe. The client checks the size zstd claims before
  making anything that big.
- **Tokens** (wire 24). Every packet's head carries a token after the kind: the one the welcome gave that machine
  (random, one a peer), both ways. The host's answers to a hello (cookie, welcome, refuse) carry the joiner's key
  instead, as only the joiner knows it. A packet whose source is forged has no token and is dropped: before, a bye
  from the host's address ended a client's party, a refuse ended a join, a welcome moved a client's players, and a
  bye from a client's address dropped it.
- **Cookies** (wire 24). A hello from an identity the host doesn't know is answered with a cookie only (SipHash-2-4
  of its address and identity with the host's secret, in 10-second periods, the last two good; no bigger than the
  hello, and the host keeps nothing). The joiner sends its hello again at once with the cookie; then it gets a slot,
  the welcome and the world. Made-up addresses never hear their cookie: they take no slots and draw nothing.
- **A rejoin** gets a new token. A client whose welcome brings another token than it holds was dropped and taken
  in again: its commands no snapshot has confirmed may already be in the world, so they are dropped, never sent to
  the new machine.
- **A client** checks each whole snapshot: base held, unpacks, hash matches, world_is_sound. Any failure asks for a
  keyframe (at most every 5 seconds while one is coming); three keyframes that make no sense end the party ("The
  host's game makes no sense."). On a new snapshot its world becomes the snapshot and its unused inputs are stepped
  again (at most 90); between snapshots it steps once with its newest input and everyone else's last
  (`Player::input`). 90 ticks past the newest snapshot it holds still: the only wait, and only when the host has
  gone quiet ("Waiting for the host..." after a second, "The host stopped answering." after 6).
- **Easing.** Where a ball would have been on the old guess, less where the new one puts it, is added to what's
  drawn (`session_seen`) and fades by a fifth a step; the camera moves with its player's first ball. Your own ball
  shows a difference over 1 unit at once, others' over 6 (a respawn).
- **Cues.** A guessed cue plays unless the same cue was heard within 2 ticks (the same tick stepped again); one from
  the host plays unless a guess within 20 ticks was it, or it came before. Remembered 90 ticks. A snapshot's cues
  from ticks the last snapshot already reached are dropped: they came with it (or were before a keyframe). Without
  that, a base older than the 90 ticks (the client's acks lost a while) played the host's cues twice.
- **Who is who.** Every machine is told the others' identities, so an identity proves nothing: a hello also carries
  the machine's key (random, told only to the host), and a hello for a known identity with another key is passed
  over (wire 22). Before, any party member could rename or re-seat another machine, or drop it with a hello and a bye
  from its own socket.
- **Snapshots that stop.** A client that holds no new snapshot for 3 seconds while the one coming in has had no new
  piece for 2 lets that one go and asks for a keyframe again (any 3 seconds); a whole world is then taken even with an
  older tick, for a host whose game started again on the same port. 30 seconds with no snapshot while the host still
  answers: "The host's game didn't come through.". "Waiting for the host..." shows once the guess holds still
  (1.5 s), not only when the host is silent. Before, a client the host still answered could hold still forever with
  nothing on screen: after one forged piece with a far tick, after the host restarted (its ticks lower), or when a
  big snapshot failed to apply with an ask already out (its pieces were dropped, the host kept waiting for acks of
  the ones it thought were in).
- **A snapshot's head** is checked against its world: the tick is the world's, its input and command counts are no
  more than this client sent. A damaged head would have held back every snapshot after it (tick) or dropped every
  command after it (counts).
- **Joining** is a hello, a welcome with the slots, then the first keyframe as a big snapshot; the joining page shows
  how much has come and has a way back. 20 seconds with no answer: "The host didn't answer."; 30 seconds welcomed
  without a world: "The host's game didn't come through.". A machine quiet 5 seconds is dropped and its players
  leave the world; if it comes back it is a new joiner. A joiner's hello carries a role byte (`Session::join_role`,
  0 a player), kept in `Machine::role` for everyone.

- **Kicks.** The leader's kick command is checked in the world, which leaves a `kick` cue; the host, seeing it after
  its step, refuses the player's machine ("You were removed from the party.") and drops it the usual way. Its hellos
  are refused again for 10 seconds (the refusal can be lost), or till the party ends by identity and key with Kick
  and block (wire 25).

### Differences from the design, and why

- Snapshots are not 60 a second on a course: a moving ball changes about 200 bytes of World a step (pos, prev_pos,
  vel, two transforms, spin, the monkey) and a camera about 60, so a step's delta with 8 balls is about 2 KB, and
  the budget makes that some 10-12 a second. The guess and the easing cover the gaps. With multi ball the far
  balls ride along older (above). Measured on the host's worlds with 42 balls: a delta 5.7-7.0 KB packed, 85% of
  it balls; zstd takes off 20-25%, so zstd alone could not carry 80 balls.
- A client does hold still after 1.5 seconds without a snapshot, rather than guessing on forever.
- The host's network time includes hashing the whole world (FNV over 64 KB) once a step when a snapshot goes out.

### Measured (tools/netsoak)

Host and 7 clients (8 players; a few clients at 2 seats when there's room), every screen in turn, random pads,
leader commands (rules, picks, lead, back to the menus), clients leaving, going quiet 3-11 s, changing seats,
rejoining; lines changed every 30 s among good (10 ms), ugly (75 ms + 0-30 jitter, 5% loss, 1% duplicates), awful
(150 ms + 0-60, 15% loss, a tenth of losses a run of 10, 2% duplicates) and capped (30 ms, 2% loss, 32 KB/s); the
last 25 s all good and the leader takes everyone to the menus; then the host goes quiet. A 10-minute run takes
about 30 s.

| run | host held up | wrong worlds | behind > 1 s on a good line | stuck joins | back at menus |
|---|---|---|---|---|---|
| 120 min mixed | 0 | 0 | 0 | 0 | all 8 |
| 30 min each: good, ugly, capped (x4 seeds), awful (14 min) | 0 | 0 | 0 | 0 | all 8 |

"Wrong" compares a client's newest snapshot with the host's world at that tick (hash), every 10th frame once its line
has been good a second: some 10,000 checks a client in the 2-hour run, none wrong. Every client told "The host
stopped answering." 6.0 s after the host went quiet.

- **Bandwidth** (the 2-hour mixed run, UDP headers counted): 17.5 KB/s down a client on average, 31.9 KB/s the
  most in any one second (budget 30); the host's upload 121 KB/s average, 206 KB/s most (budget 250).
- **CPU**: the host's network (its update, plus its step less the world's step) 0.18 ms a frame on average at 8
  players; 10 frames in 432,000 over 2 ms (most 7 ms: stage loads in the step that the estimate doesn't catch, as
  far as I can tell). A client's step, guesses included, 0.05 ms on average, 8 ms at most (a 90-step replay).
- **Your own ball**, guessed against where the host had it at the same tick: 0.000 on good lines, under 0.3 units on
  ugly ones, 0.2-2 on average in the mixed run. The misses come from runs of lost packets longer than the 12 inputs
  each packet repeats (awful lines): the host never had those inputs and held the last pad.
- **Drawn balls** that move over half a unit off their own path in a frame: on good lines as often as on the host's
  own screen (respawns, wormholes; 1,673 against 1,632 in 30 minutes). In the mixed run about twice the host's, which
  counts the easing (a fifth of a big correction a frame) as well as the snaps.
- **Memory**: 80 MB after 20 s, 88-98 MB after two hours, flat after the first minutes (the rig's own maps grow with
  every new port).
- **Joins**: 0.1-0.4 s on good lines, up to 3.5 s on awful ones. Once, in a capped run of an earlier build, a joiner
  got "The host's game didn't come through." after 30 s; four capped runs since (snapshot numbers now one count for
  all clients, so a machine that comes back can't mistake a new snapshot for an old one) haven't repeated it, and
  the rig now logs what the join was waiting for if it does.
- **Real games**: 2 and 4 processes on loopback (OPENMKB_NET_LOOPBACK=1, joining by 127.0.0.1 and the port from the
  host's log), on a course and in Monkey Fight: every machine sees every ball, each its own view, one keyframe a
  client and no refused snapshots; when the host closed, the clients said "The host closed the party." and went to
  the menus.

### Attacked (tools/netsoak --attack NAME, 2026-12-08)

Each scenario does one thing to a party on the fake wire and says whether it came through. All come through now;
the first four broke before the fixes above, and badhost wrote a piece into an emptied list.

| attack | what it does | before | now |
|---|---|---|---|
| spoof | a member sends a hello (4 seats, another name) and a bye with alice's identity from another socket | alice renamed, re-seated, dropped | ignored |
| forged | one Snapshot piece from the host's address with a tick a million ahead | alice held still for good, no words | caught up in 3 s |
| hostreset | the host's game (an hour in) restarts on its port with a new world | alice held still for good | caught up in 3 s |
| badhost | three unsound keyframes, the last piece twice | piece written into an empty list (no crash seen) | "makes no sense" |
| fuzz | 70,000 garbage, cut and changed packets in 30 s at the host (strangers, bob's address) and at alice (the host's) | alice's truth tick set to a damaged head's, held for good | host stepped every frame, both clients hold its world 12 s later |
| flood | 12,000 hellos from made-up machines in 10 s | party full meanwhile (backlog) | same; alice unharmed, carol in after |
| cues | alice's acks lost 2 s at a time in Monkey Fight, her pad still | 2.3x the host's cues | 1.3x (her guesses run up to 90 ticks on) |
| games | every party game at once and taking turns: the player up leaves, one joins, one goes quiet, one sits idle | | idle holds up bowling (turns) and billiards (backlog) |
| badbig | a big snapshot damaged twice | (no snapshot over 6 pieces came in the rig's worlds) | |
| forge | a bye to the host from alice's address; a bye, a welcome and a refuse to clients from the host's | alice dropped, bob sent home, alice's player moved to 7, carol turned away | all ignored (wire 24) |
| flood (again) | the same 12,000 hellos | party full (4 machines), carol "The party is full." | 3 machines at most (the real ones), carol in during the flood (wire 24) |
| rejoin | alice's command goes in, she goes quiet with the host's answers lost, is dropped, comes back | the host put her command in again | not again (wire 24) |

Multi ball (`netsoak --multi 3`: the leader keeps multi ball at 10 and the party on the courses; 8 players, up to
80 balls), seed 7, before relevance and after:

| run | behind > 1 s on a good line | own ball over 1 unit off (frames) | down a client avg / most | host up avg / most |
|---|---|---|---|---|
| 10 min mixed, before | 89 | 56,000 | 16.8 / 30.9 KB/s | 116 / 194 KB/s |
| 10 min mixed, after (60-tick cap, first try) | 0 | 16,400 | 18.4 / 33.4 KB/s | 127 / 205 KB/s |
| 10 min mixed, after (as built, wire 24) | 0 | 5,200 | 18.9 / 31.5 KB/s | 130 / 202 KB/s |
| 10 min mixed, after main merged (wire 26; 18,800 frames at 40+ balls against 12,300) | 0 | 19,600 | 22.0 / 31.4 KB/s | 152 / 205 KB/s |
| 4 min good, before / after | 34 / 0 | 0 / 4 | 18.4 / 17.5 KB/s avg | |
| 4 min ugly, before / after | 0 / 0 | 785 / 48 | 16.9 / 19.1 KB/s avg | |

The "wrong" check now compares the world but its balls by hash, and each ball with the host's at its own tick
(the snapshot's tick less the ball's age): 0 wrong in every run. The plain mixed seed-7 soak (the one in the
backlog, 347 checks behind on main that day, 51 when rerun here) comes out 0 behind, own ball over 1 unit off in
9,400 frames against 21,700. The host's network 0.18-0.25 ms a frame on average, never over 3.5 ms.

The soak's "back at the menus" check fails now and then on awful lines (before these changes too): in the calm the
leader's wandering pad picks menu items again after its Back to the menus.

## Soaked (2026-12-09)

What landed on 2026-12-09 had only been played alone: game 1's Extra intro, ending, staff roll, name entry and GAME
OVER; game 2's story scenes; the prize-giving in all twelve game 2 party games; Shot's intro and RESULT2; Boat's
podium; Golf 2 under par; the records questions; Practice's reached floors; Bowling 2's Strike; Race 2's items;
game 2's switches; Exit game; Watch. `netsoak --attack flows` (tools/netsoak/attacks_flows.cpp; `flows:NAME` for
some) plays each with the host and three clients over the fake wire. alice leads, dave joins 2 s in, erin joins
4 s after the flow's moment (in the ceremony, the speech, the roll...), alice leaves (the lead passes on) and bob
goes quiet 3 s later. In some flows carol's pad lets go, and in the "idle leader" ones the host leads with its pad
let go. The rig does main.cpp's part around the world the way main.cpp does it: the leader's scene_done when its
own scene is over, each machine's answer to a records question, the leader's reached floors. It fails on any host
world world_is_sound refuses, a flow that doesn't reach its end (the menus, Extra's first floor...) in its time, a
client still in that doesn't hold the host's world at the end, and any snapshot a client refused.
`NETSOAK_JUNK=1` also changes bytes in a copy of the host's world every 5 seconds, in today's parts (the
prize-giving, ending, name entry (both games'), staff roll, Shot, Boat, Tennis, players, reached, Race, Bowling, switches). Then it
steps any copy world_is_sound takes for 2 s. `NETSOAK_TOLD_ONCE=1` brings back the old scene_done rule.

Found and fixed:

| what | how it showed | the cause | fix |
|---|---|---|---|
| a story scene held for good | the leader leaves near a scene's end, and the party stays in the scene forever | main.cpp sent scene_done once, when this machine's scene ended. A machine whose scene was over before the lead came to it never sent one. A leader who left took an unsent one with them | scene_done goes again each second while this machine leads and the world is still in the scene (end_story_scene ignores the late ones) |
| Monkey Tennis: no one can join or watch | every client says "The host's game makes no sense." 1 s in | the monkeys' balls began with a zero matrix, which move_party_ball turned into NaNs, so world_is_sound (rightly) refused every world | tennis.cpp gives them translation(pos) as baseball does |
| game 1's name entry and everything after | every client says "makes no sense" once name entry starts | last_cue_kind was still `commend`, so world_is_sound refused worlds with a name_push cue, and the snapshot cue reader dropped those cues | last_cue_kind is `name_push` |
| a leader who does nothing holds the party | the prize-giving (all twelve, Boat's podium, Shot's RESULT2, Golf 2 under par) and game 1's ending speech wait for the leader's A forever | these gates had no clock; menus and results screens must not wait on someone idle | `leader_away` (turn_clock.cpp): with others in the party, the leader doing nothing for the turn clock's wait and countdown (25 s) counts as A, then every 5 s after that (one speech page each). Alone, it waits for A as the originals do |

Game 2's staff roll (2026-12-09): "game 2 staff roll (Challenge)" and "... carol idle from it" come through to the results, scene 10 through the roll to 11, and `NETSOAK_JUNK=1` on the roll took 1530 changed worlds as sound with none unsound after stepping.

Then, all 37 flows come through: no unsound host world, no refused snapshot, every client still in holds the host's
world, and every flow reaches its end. Some details:

- **Story scenes** 0, 3, 10 (to game 2's staff roll, 11, then the menus) and 11: the leader leaving with their own scene unfinished,
  dave joining mid-scene. With `NETSOAK_TOLD_ONCE=1` all four held for good.
- **Game 1's end**: Beginner and Expert ending, the speech, the staff roll, name entry, GAME OVER, back at the
  menus in 400-480 s (the roll is each player's own and long). Also with the leader leaving in the speech, carol
  idle all the way, erin joining in the speech, and the staff roll straight.
- **Prize-givings**: all twelve game 2 party games ended with --end-at's setup, the leader leaving 5 s into the
  ceremony and erin joining in it. Also Shot's intro with the leader leaving in it, Shot alone with the others
  watching (the lone records question, answered by the host's machine), Golf 2 from hole 16 under par, Bowling 2
  Strike and Race 2 played for a minute or more first.
- **Records**: a question to a player whose machine leaves goes with the player (leave_world clears it). One whose
  answer is late isn't waited on: the ceremony takes place 0. Nothing anywhere waits on an answer.
- **Exit game** (to_menu 1) from a game 2 course and from a Story stage after the leader left: the first page.
  **Reached** floors from the leader: in the world at once and on every client. **Watch** on a course, then
  playing again: carol back from the next stage.
- **Junk** (`NETSOAK_JUNK=1`, all 37 flows): 22,063 changed worlds that world_is_sound took, each stepped 2 s on
  the host's code: no crash. Four came out of their steps as worlds world_is_sound refuses (two in game 1's ending,
  two in Race 2). A host sending junk like that gets refused a step later, which is safe. Found and closed
  (party20): Race 2's slip, a multiplier of the ball's speed, wasn't checked (junk 1e24 blew every ball up), so
  drag, slip, push, gravity, size and a shot's turn now must be in the ranges the step keeps them in; game 1's
  ending speech with more lines left than 4 less those shown went to line 5 (line + lines <= 4 now); a staff
  roll letter's float of -1e34 put NaN into a ball (every ending and roll float is now fair, and their speeds
  under 1000). The rig now prints, for each such world, the junk bytes and the first word of the bad step that
  makes it unsound on its own.
- **Real games** on loopback (OPENMKB_NET_LOOPBACK=1, `--host yes` and `--join 127.0.0.1:PORT`): Monkey Tennis
  `--end-at 600`, with the client joining in the match. The client saw the match and the prize-giving (one keyframe,
  no refused snapshot), and with the host's pad let go the party went on to the menus by itself. A story scene
  (`--cutscene 2`, its last part) with the client joining 3 s into it: the host's scene_done took both to World 3's
  board, and the scene_done sent again each second didn't move it past that.
- **Not covered by the rig**: View stage is a page on one machine and changes no World. With it open, that
  machine's pads let go, like any page, so a leader looking around is an idle leader (above).
