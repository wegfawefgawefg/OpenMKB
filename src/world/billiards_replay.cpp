// Monkey Billiards 2's replay of the shot that won the rack, from three views: the shot from its
// start, its last 160 steps from the foot end, its last 100 from the pocket. The original keeps a
// ring of every ball's place each step; ours keeps the balls as the shot began and runs the table
// again, which comes out the same. decomp2: mini_billiards_5.c (fn_6_2A68C, fn_6_2AEA0, fn_6_2B810)
#include "world/billiards.hpp"

#include "math/trig.hpp"

#include "world/step.hpp"
#include "world/target.hpp"

#include <algorithm>

static constexpr int replay_balls = most_numbered + 1;
static constexpr int ring_records = 4800; // the original's ring: its frames are 4800 / balls
static constexpr int falling_kept = -24;  // the key ball's fall is kept while its count is below
static constexpr int last_view = 2;
static constexpr int pocket_hold = 30; // the pocket view holds still at its end

bool replays_shot(const Billiards& billiards) {
    return billiards.game == Game::two && !billiards.together;
}

// decomp2: bil_aim: the shot as it leaves the cue
void keep_shot_start(Billiards& billiards) {
    std::copy_n(billiards.balls.begin(), replay_balls, billiards.shot_start.begin());
    billiards.replay_end = 0;
    billiards.roll_frames = 0;
    billiards.replay_view = 0;
    billiards.replay_key = 0;
}

int replay_ball(const Billiards& billiards) {
    if (billiards.rule == PoolRule::rotation) {
        return billiards.replay_key != 0 ? billiards.replay_key : most_numbered;
    }
    return key_ball(billiards);
}

// decomp2: fn_6_2A68C: a step of the shot is kept while the key ball is up or just went down
// (rotation: every step till the side goes past 60, then while that ball has just gone down)
void count_shot_frame(Billiards& billiards) {
    billiards.roll_frames = static_cast<std::int16_t>(std::min(billiards.roll_frames + 1, 0x1FFF));
    if (billiards.rule == PoolRule::rotation) {
        if (billiards.replay_key == 0 || billiards.balls[billiards.replay_key].state <= falling_kept) {
            billiards.replay_end = billiards.roll_frames;
        }
        return;
    }
    const TableBall& key = billiards.balls[static_cast<std::size_t>(key_ball(billiards))];
    if (key.state == 1 || key.state <= falling_kept) {
        billiards.replay_end = billiards.roll_frames;
    }
}

// one step of the shot again: the fall counts, then the table as step_roll runs it
static void replay_frame(Billiards& billiards, bool count_falls) {
    if (count_falls) {
        for (TableBall& ball : billiards.balls) {
            if (ball.state < 0 && ++ball.state == 0) {
                ball.vel = {0, 0, 0};
            }
        }
    }
    TableEvents events;
    for (int i = 0; i < 3; ++i) {
        events.count = 0;
        table_step(billiards.balls, events);
    }
    keep_on_table(billiards.balls, billiards.numbered + 1);
}

// the balls as they were `frame` steps into the shot
static void replay_to(Billiards& billiards, int frame) {
    std::copy_n(billiards.shot_start.begin(), replay_balls, billiards.balls.begin());
    for (int f = 0; f < frame; ++f) {
        replay_frame(billiards, true);
    }
}

// decomp2: fn_6_2AEA0: the first step the ring still holds
static int first_kept(const Billiards& billiards) {
    const int count = billiards.numbered + 1;
    return std::max(0, billiards.replay_end - ring_records / count + 1);
}

static void start_view(Billiards& billiards) {
    const int first = first_kept(billiards);
    int frame = first;
    const TableBall& key = billiards.balls[static_cast<std::size_t>(replay_ball(billiards))];
    if (billiards.replay_view == 1) {
        frame = billiards.replay_end - 160;
        billiards.roll_eye = {44.48336f, 12.5f, 0};
    } else if (billiards.replay_view == 2) {
        // from inside the pocket nearest the key ball
        int nearest = 0;
        float best = 1000000;
        for (int i = 0; i < 6; ++i) {
            const Pocket& pocket = pockets[static_cast<std::size_t>(i)];
            const float d = sum_of_squares(pocket.pos.x - key.pos.x, pocket.pos.z - key.pos.z);
            if (d < best) {
                best = d;
                nearest = i;
            }
        }
        const Pocket& pocket = pockets[static_cast<std::size_t>(nearest)];
        billiards.roll_eye = {pocket.pos.x - pocket.dir_x * pocket.radius, 1, pocket.pos.z - pocket.dir_z * pocket.radius};
        frame = billiards.replay_end - 100;
    }
    frame = std::max(frame, first);
    billiards.replay_frame = static_cast<std::int16_t>(frame);
    replay_to(billiards, frame);
    billiards.steps = 0;
}

void start_replay(World& world) {
    Billiards& billiards = world.billiards;
    std::copy_n(billiards.balls.begin(), replay_balls, billiards.shot_end.begin());
    billiards.phase = PoolPhase::replay;
    billiards.replay_view = 0;
    start_view(billiards);
}

// decomp2: fn_6_2B810. true when it's over
bool step_replay(World& world) {
    Billiards& billiards = world.billiards;
    const int end = billiards.replay_end;
    if (anyone_pressed(world, button_a) && billiards.replay_frame < end && billiards.steps > 1) {
        billiards.replay_frame = static_cast<std::int16_t>(end + 1);
        billiards.replay_view = last_view;
    }
    if (billiards.replay_frame <= end) {
        replay_frame(billiards, false);
    }
    billiards.replay_frame = static_cast<std::int16_t>(billiards.replay_frame + 1);
    const bool view_over = billiards.replay_view == last_view ? billiards.replay_frame >= end + pocket_hold
                                                              : billiards.replay_frame > end;
    if (!view_over) {
        return false;
    }
    billiards.replay_view += 1;
    if (billiards.replay_view <= last_view) {
        start_view(billiards);
        return false;
    }
    // the balls stay as the replay left them, the cue ball where it stopped; the key ball (rotation:
    // the 15) is up again and set to fly. decomp2: fn_6_2B810's end
    billiards.balls[0] = billiards.shot_end[0];
    const int key = billiards.rule == PoolRule::rotation ? most_numbered : key_ball(billiards);
    for (int i = 1; i < replay_balls; ++i) {
        TableBall& ball = billiards.balls[static_cast<std::size_t>(i)];
        ball.state = ball.state != 0 ? 1 : 0; // the original's record keeps only "there"
        ball.vel = {0, 0, 0};
        ball.spin = no_spin();
    }
    billiards.balls[static_cast<std::size_t>(key)].state = 1;
    billiards.balls[static_cast<std::size_t>(key)].vel.y = 0.4f;
    // the camera from behind the cue ball, away from the key ball
    const TableBall& cue = billiards.balls[0];
    const TableBall& flying = billiards.balls[static_cast<std::size_t>(key)];
    Vec3 away = {cue.pos.x - flying.pos.x, 0, cue.pos.z - flying.pos.z};
    normalize(away);
    billiards.roll_eye = {cue.pos.x + away.x * 24.866955f, 2, cue.pos.z + away.z * 24.866955f};
    billiards.replay_view = replay_done;
    return true;
}
