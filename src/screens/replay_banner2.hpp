#pragma once
// Game 2's replay banner over its attract replays: the replayed floor's name and REPLAY at the top
// left, sliding in from the left, out and in again for each replay, kept left of the rankings' wipe.
// decomp2: ranking_screen.c replay_banner_* (adv.c shows it at 2160, closes it at 90)
#include "screens/attract_replay.hpp"
#include "screens/draw.hpp"

struct ReplayBanner2 {
    bool active = false;
    int state = 0; // 0 still, 1 to come in, 2 in, 3 out for the next replay, 4 out for good
    int slot = -1; // the replay it names
    float x = 0, last_x = 0, to = 0;
    float width = 0;
    char name[40] = {};
};

// decomp2: replay_banner_reset: out at the left, naming `slot`
void reset_replay_banner2(ReplayBanner2& banner, const ReplayShelf& shelf, int slot);
// decomp2: u_show_some_ranking_sprite
void show_replay_banner2(ReplayBanner2& banner, const ReplayShelf& shelf, int slot);
// decomp2: replay_banner_close(0): out to the left
void close_replay_banner2(ReplayBanner2& banner);
// decomp2: update_replay_banner, once a step
void step_replay_banner2(ReplayBanner2& banner, const ReplayShelf& shelf, int slot);
// decomp2: draw_replay_banner; `wipe` the rankings' wipeX
void draw_replay_banner2(Canvas& canvas, const ReplayBanner2& banner, float part, float wipe);
