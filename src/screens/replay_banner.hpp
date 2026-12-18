#pragma once
// The replay banner over the attract replays under the rankings: the replayed floor's name and REPLAY at the
// top left, sliding in from the left, out and in again for each replay, kept left of the rankings' wipe.
// decomp: ranking_screen.c replay_banner_* (game 1: the course's square, FLOOR n, the player's name's REPLAY);
// decomp2: the same (the course and floor, REPLAY). adv.c shows it at 2160 and closes it at 90.
#include "screens/attract_replay.hpp"
#include "screens/draw.hpp"

struct ReplayBanner {
    bool active = false;
    int state = 0; // 0 still, 1 to come in, 2 in, 3 out for the next replay, 4 out for good
    int slot = -1; // the replay it names
    float x = 0, last_x = 0, to = 0;
    float width = 0;
    char name[40] = {};
    Game game = Game::one;
    int difficulty = 0;      // game 1's square: the header's difficulty
    std::uint16_t flags = 0; // the header's REPLAY_FLAG_*
    char player[5] = {};     // game 1's: the header's playerName
};

// decomp: replay_banner_reset: out at the left, naming `slot`
void reset_replay_banner(ReplayBanner& banner, const ReplayShelf& shelf, int slot);
// decomp: u_show_some_ranking_sprite
void show_replay_banner(ReplayBanner& banner, const ReplayShelf& shelf, int slot);
// decomp: replay_banner_close(0): out to the left
void close_replay_banner(ReplayBanner& banner);
// decomp: update_replay_banner, once a step
void step_replay_banner(ReplayBanner& banner, const ReplayShelf& shelf, int slot);
// decomp: draw_replay_banner; `wipe` the rankings' wipeX (unk12C)
void draw_replay_banner(Canvas& canvas, const ReplayBanner& banner, float part, float wipe);
