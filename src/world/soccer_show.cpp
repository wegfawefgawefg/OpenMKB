// Monkey Soccer's states around the play: the teams walking on, a goal's replay and celebration,
// the end of the match, the tournament's next team, the commendation, and A to go on.
// decomp2: mini_futsal.c (futsal_plan_perform, futsal_plan_versus, futsal_walk_way, the VERSUSDISP,
// REPLAY, PERFORM, GAMEOVER, VER_RESTART and COMMEND states, futsal_skip_pressed)
#include "math/trig.hpp"
#include "world/soccer.hpp"
#include "world/soccer_play.hpp"
#include "world/step.hpp"
#include "world/world.hpp"

static float absf(float v) {
    return v < 0 ? -v : v;
}

// the losers' way off the pitch, and the next team's way on (the tournament). decomp2: futsalWayOff, futsalWayOn
static constexpr Vec3 way_off[] = {{-15.75f, 0.5f, 0.0f}, {-17.25f, 0.5f, 0.0f}, {-20.0f, 0.5f, -1.15f},
                                   {-22.1f, 1.0f, -1.15f}, {-29.9f, 1.0f, -1.15f}};
static constexpr Vec3 way_on[] = {{20.57f, 0.5f, 2.71f}, {19.87f, 0.5f, 0.0f}, {15.17f, 0.5f, 0.0f}, {12.6f, 0.5f, 0.0f}};
static constexpr int title_spots = 36; // decomp2: futsalTitleSpots

// sends a man along a way, point by point; false while there is a next point. decomp2: futsal_walk_way
static bool walk_way(SoccerMan& man, const Vec3* way, int n) {
    for (int i = 0; i < n; ++i) {
        if (sum_of_squares(way[i].x - man.pos.x, way[i].z - man.pos.z) < 0.09f) {
            man.spot = man.dest = i + 1 < n ? way[i + 1] : way[i];
            return i + 1 >= n;
        }
    }
    float best_dist = 10000.0f;
    int best = 0;
    for (int i = 0; i + 1 < n; ++i) {
        const float dist = segment_distance(way[i].x, way[i].z, way[i + 1].x, way[i + 1].z, man.pos.x, man.pos.z);
        if (dist < best_dist) {
            best = i + 1;
            best_dist = dist;
        }
    }
    man.spot = man.dest = way[best];
    man.role = SoccerRole::path;
    return true;
}

// the winning team: the goals, then the penalties
int soccer_winner(const Soccer& soccer) {
    const SoccerMatch& match = soccer.match;
    if (match.score[0] > match.score[1] ||
        (match.score[0] == match.score[1] && soccer.play.score[0] > soccer.play.score[1])) {
        return 0;
    }
    return 1;
}

// has A (or Start) been pressed to go on? -1: by both teams, else by one team (the other one, if it
// is the computer). Any person on a team presses for it. decomp2: futsal_skip_pressed
bool skip_pressed(Soccer& soccer, int team) {
    if ((soccer.match.com[0] && soccer.match.com[1]) || soccer.state.timer <= 60) {
        return false;
    }
    std::array<bool, 2> pressed = {false, false};
    for (int p = 0; p < max_players; ++p) {
        if (soccer.man_of[p] >= 0 && (soccer.person_pads[p].pressed & (soccer_pad_a | soccer_pad_start))) {
            pressed[soccer.team_of[p] & 1] = true;
        }
    }
    if (team == -1) {
        for (int i = 0; i < 2; ++i) {
            if (soccer.match.com[i] || pressed[i]) {
                soccer.state.skip |= static_cast<std::uint8_t>(1 << i);
            }
        }
        return soccer.state.skip == 3;
    }
    return soccer.match.com[team] ? pressed[1 - team] : pressed[team];
}

// how and where a goal (or the match) is celebrated: with the scorer somewhere away from the other
// team. decomp2: futsal_perform_place
void perform_place(World& world, int scorer) {
    Soccer& soccer = world.soccer;
    SoccerMatch& match = soccer.match;
    const SoccerState& state = soccer.state;
    const SoccerMan& man = soccer.men[scorer % soccer_men];
    const int team = man.team;
    if (state.state == SoccerStage::gameover) {
        match.pose = 1;
    } else if (match.score[state.goal_team & 1] < match.score[1 - (state.goal_team & 1)]) {
        match.pose = 4;
    } else if (state.star / soccer_side == state.goal_team) {
        match.pose = static_cast<std::int8_t>((soccer_rand(world) & 0x7FFF) % 3);
    } else {
        match.pose = 3; // an own goal
    }
    Vec3 pos = man.pos;
    if (match.pose != 3) {
        for (int j = 0; j < 1000; ++j) {
            const float margin = j < 500 ? 5.0f : 2.5f;
            pos.x = state.state == SoccerStage::gameover
                        ? (15.75f - margin) * soccer_rand_float(world) - 0.5f * (15.75f + margin)
                        : margin + (2.0f * ((15.75f - margin) * soccer_rand_float(world)) - 15.75f);
            pos.y = 0.5f;
            pos.z = margin + (2.0f * ((8.25f - margin) * soccer_rand_float(world)) - 8.25f);
            if (sum_of_squares(pos.x - man.pos.x, pos.z - man.pos.z) > 248.0625f) {
                continue;
            }
            int k = 0;
            for (; k < soccer_side; ++k) {
                const SoccerMan& rival = soccer.men[k + (1 - team) * soccer_side];
                if (sum_of_squares(rival.pos.x - pos.x, rival.pos.z - pos.z) < margin * margin) {
                    break;
                }
            }
            if (k == soccer_side) {
                break;
            }
        }
    }
    match.star_dir = {-1.0f, 0.0f};
    match.star_pos = pos;
}

// those who have arrived cheer (`team`) or sulk (the others, with `losers`). decomp2: futsal_perform_poses
static void perform_poses(Soccer& soccer, int team, bool losers) {
    for (SoccerMan& man : soccer.men) {
        if (man.steer_time >= 30 ||
            !(sum_of_squares(man.face.sin - man.dir.sin, man.face.cos - man.dir.cos) < 0.9848077f)) {
            continue;
        }
        if (man.team == team) {
            if (soccer.match.pose != 4) {
                man.action = 6;
                man.action_sub = 0;
            }
        } else if (losers && soccer.match.pose != 3) {
            man.action = 7;
            man.action_sub = 0;
        }
    }
}

// the men's places in a celebration: the scorer at match.star_pos, his team-mates round him in the
// pose's shape, the others stop where they are. decomp2: futsal_plan_perform (no skid marks to mend)
static void plan_perform(World& world) {
    static constexpr Vec3 poses[5][4] = {
        {{-1.0f, 0, 1.0f}, {-1.0f, 0, -1.0f}, {-2.0f, 0, 2.0f}, {-2.0f, 0, -2.0f}},
        {{-1.1f, 0, 0}, {-2.2f, 0, 0}, {-3.3f, 0, 0}, {-4.4f, 0, 0}},
        {{0, 0, 1.1f}, {0, 0, 2.2f}, {0, 0, 3.3f}, {0, 0, 4.4f}},
        {{-1.0f, 0, 1.0f}, {-1.0f, 0, -1.0f}, {1.0f, 0, 1.0f}, {1.0f, 0, -1.0f}},
        {{-100.0f, 0, 0}, {-100.0f, 0, 0}, {-100.0f, 0, 0}, {-100.0f, 0, 0}},
    };
    Soccer& soccer = world.soccer;
    SoccerState& state = soccer.state;
    const SoccerMatch& match = soccer.match;
    const int pose = match.pose < 0 || match.pose > 4 ? 0 : match.pose;
    state.field = SoccerField::halftime;
    state.spots[match.kickoff] = kickoff_spots_of(soccer, match.kickoff);
    state.spots[1 - match.kickoff] = receive_spots_of(soccer, 1 - match.kickoff);
    int star_index = state.star;
    if (state.state != SoccerStage::perform) {
        star_index = soccer_winner(soccer) * soccer_side;
    }
    const SoccerMan star = soccer.men[star_index % soccer_men];
    // the tournament's losers walk off (their skid marks to mend are not kept)
    const bool walk_off = state.state == SoccerStage::gameover && state.mode == 1 && star.team == 0;
    int fetcher = -1;
    if (pose == 4) {
        std::array<Vec3, soccer_men> places{};
        for (int i = 0; i < soccer_men; ++i) {
            places[i] = soccer.men[i].pos;
        }
        const Vec3 far = soccer.ball.pos[120];
        if (far.x * far.x + far.z * far.z > 0.0001f) {
            fetcher = first_to_ball(soccer, star.team * soccer_side, star.team * soccer_side + soccer_side, places);
        }
    }
    int n = 0;
    for (int i = 0; i < soccer_men; ++i) {
        SoccerMan& man = soccer.men[i];
        man.role = SoccerRole::base;
        if (star.team != man.team) {
            if (walk_off) {
                walk_way(man, way_off, 5);
            } else {
                man.dest = man.spot = {0.001f + man.pos.x, 0, 0.001f + man.pos.z};
            }
            continue;
        }
        if (pose == 4) {
            if (man.index == fetcher) {
                if (absf(man.dest.x) < 15.25f) {
                    Vec3 dir = {man.dest.x - man.pos.x, 0, man.dest.z - man.pos.z};
                    normalize(dir);
                    man.dest.x += 2.0f * dir.x;
                    man.dest.z += 2.0f * dir.z;
                }
                man.spot = man.dest;
            } else {
                const Vec3 spot = spot_of(soccer, man.team, i);
                man.dest = man.spot = {state.side[man.team] * spot.x, spot.y, spot.z};
            }
            man.dir = face_dir(man.pos, soccer.ball.pos[soccer.ball.cur]);
        } else if (star.index == man.index) {
            switch (pose) {
            case 1: {
                const Angle turn = static_cast<Angle>(match.frame * 0x111);
                const SoccerDir dir = {sine(turn), cosine(turn)};
                man.dest = man.spot = {match.star_pos.x + 5.0f * dir.sin, 0, match.star_pos.z + 5.0f * dir.cos};
                man.dir = dir;
                break;
            }
            case 2: {
                man.dest = man.spot = match.star_pos;
                const Angle turn = static_cast<Angle>(match.frame * 0x111);
                man.dir = {sine(turn), cosine(turn)};
                break;
            }
            default:
                man.dest = man.spot = match.star_pos;
                man.dir = match.star_dir;
                break;
            }
        } else {
            // the pose's shape, turned and moved with the star
            const Vec3 p = poses[pose][n < 4 ? n : 3];
            const float s = star.face.sin, c = star.face.cos;
            man.dest = man.spot = {star.pos.x + c * p.x + s * p.z, star.pos.y + p.y, star.pos.z - s * p.x + c * p.z};
            if (pose == 1 || pose == 3) {
                man.dir = face_dir(man.pos, star.pos);
            } else {
                man.dir = star.face;
            }
            n += 1;
        }
        if (pose != 3 && pose != 4) {
            man.dribble = 1;
        }
    }
    goal_detours(soccer);
}

// the men's places before a match: in two lines, the second team coming in. decomp2: futsal_plan_versus
static void plan_versus(World& world) {
    Soccer& soccer = world.soccer;
    soccer.state.spots = {title_spots, title_spots};
    const int first_team = soccer.men[0].team;
    for (int i = 0; i < soccer_men; ++i) {
        SoccerMan& man = soccer.men[i];
        man.role = SoccerRole::base;
        const Vec3 spot = spot_of(soccer, man.team, i);
        if (man.team == first_team) {
            man.dest = man.spot = {-spot.x, spot.y, spot.z};
            man.dir = {-1.0f, 0.0f};
        } else if (absf(man.pos.x) < 14.174999f && absf(man.pos.z) < 7.4249997f) {
            man.dest = man.spot = spot;
            man.dir = {-1.0f, 0.0f};
        } else {
            walk_way(man, way_on, 4);
            man.dir = {0.0f, -1.0f};
        }
    }
}

// the men walk and the ball rolls, nothing else. The states' main functions share it
static void move_all(World& world) {
    run_players(world);
    part_players(world.soccer);
    move_players(world.soccer);
    do_kick(world);
    move_ball(world.soccer);
}

// decomp2: futsal_versus_init
void versus_init(World& world) {
    Soccer& soccer = world.soccer;
    reset_match(world);
    place_men(world, soccer.match.kickoff);
    int sound = 0x3B1;
    if (soccer.state.mode == 1) {
        static constexpr int rounds[4] = {0x3AC, 0x3AD, 0x3AE, 0x3AF};
        sound = rounds[soccer.state.round & 3];
    } else if (soccer.state.mode == 2) {
        sound = 0x36A;
    }
    add_soccer_cue(world, SoccerCue::announce, 0, soccer_ball_pos(soccer), sound);
}

// five seconds of the teams in their lines; then the HUD. decomp2: futsal_versus_main
void versus_main(World& world) {
    Soccer& soccer = world.soccer;
    read_pads(world);
    plan_versus(world);
    move_all(world);
    if (soccer.state.timer < 300) {
        return;
    }
    if (soccer.state.mode == 2) {
        soccer.state.next_state = SoccerStage::pk_coin;
        return;
    }
    soccer.state.next_state = SoccerStage::restart;
    soccer.match.radar = 1;
    soccer.match.hud = 1;
}

// the goal's last kicks: whose it was and from when the replay shows it, its view
// decomp2: futsal_replay_init, futsal_find_goal (the view keeps the recording)
void replay_init(World& world) {
    Soccer& soccer = world.soccer;
    SoccerState& state = soccer.state;
    const int team = state.goal_team & 1;
    // the last kick of the scoring team, or of anyone (an own goal)
    int kick = state.kick_frame[team];
    state.star = state.kick_man[team];
    if (kick <= 0) {
        kick = state.kick_frame[0] > state.kick_frame[1] ? state.kick_frame[0] : state.kick_frame[1];
        state.star = state.scorer;
    }
    int frames = soccer.match.frame - 1 - (kick - 12);
    frames = frames < 0 ? 0 : frames > 60 ? 60 : frames;
    state.replay_steps = static_cast<std::int16_t>(4 * frames);
    for (;;) {
        state.replay_angle = static_cast<std::int8_t>((soccer_rand(world) & 0x7FFF) % 13);
        const int a = state.replay_angle;
        const bool bad = state.side[team] < 0 ? a == 4 || a == 7 || a == 8 || a == 10
                                              : a == 5 || a == 6 || a == 9 || a == 11;
        if (!bad) {
            break;
        }
    }
    clear_sounds(soccer);
    state.speed = 0.25f;
    soccer.match.replay_freeze = 1;
}

// the view shows the recording, a quarter as fast. decomp2: futsal_replay_main
void replay_main(World& world) {
    Soccer& soccer = world.soccer;
    read_pads(world);
    change_tactics(soccer);
    soccer.match.replay = 1;
    if (soccer.state.timer + 1 >= soccer.state.replay_steps) {
        soccer.match.kickoff = static_cast<std::int8_t>(1 - (soccer.state.goal_team & 1));
        soccer.state.next_state = SoccerStage::perform;
        soccer.state.speed = 1.0f;
    }
}

// decomp2: futsal_perform_init
void perform_init(World& world) {
    static constexpr std::int8_t angles[7] = {0, 1, 4, 5, 8, 9, 12}; // decomp2: futsalPerformAngles
    Soccer& soccer = world.soccer;
    soccer.state.perform_angle = angles[(soccer_rand(world) & 0x7FFF) % 7];
    perform_place(world, soccer.state.star);
}

// six seconds of the scorer's team celebrating. decomp2: futsal_perform_main
void perform_main(World& world) {
    Soccer& soccer = world.soccer;
    SoccerMatch& match = soccer.match;
    read_pads(world);
    change_tactics(soccer);
    plan_perform(world);
    move_all(world);
    perform_poses(soccer, soccer.state.goal_team, true);
    if (soccer.state.timer < 360 && !skip_pressed(soccer, soccer.state.goal_team & 1)) {
        return;
    }
    if (match.time != 0 && match.half <= 1) {
        soccer.state.next_state = SoccerStage::restart;
    } else if (match.half == 0 || match.score[0] == match.score[1]) {
        soccer.state.next_state = SoccerStage::halftime;
        sound_end(world, true);
    } else {
        soccer.state.next_state = SoccerStage::gameover; // a golden goal
        sound_end(world, false);
    }
}

// decomp2: futsal_gameover_init
void gameover_init(World& world) {
    // the original passes man 1 for the second team, not man 5
    perform_place(world, soccer_winner(world.soccer));
    world.soccer.match.radar = 0;
    queue_sound(world.soccer, 0x36E, 30);
    add_soccer_cue(world, SoccerCue::game_over, 0, soccer_ball_pos(world.soccer));
}

// the tournament's next team: the beaten one walks off, the next walks on
static void next_round(World& world) {
    Soccer& soccer = world.soccer;
    static constexpr std::int8_t charas[4] = {3, 2, 1, 0};
    static constexpr std::int8_t formations[4] = {1, 0, 2, 1};
    soccer.state.round += 1;
    soccer.match.chara[1] = charas[soccer.state.round & 3];
    soccer.match.formation[1] = formations[soccer.state.round & 3];
    soccer.state.think_time = static_cast<std::int8_t>(soccer.state.think_time - soccer.state.think_left / 8);
    if (soccer.state.think_time < 1) {
        soccer.state.think_time = 1;
    }
    soccer.state.next_state = SoccerStage::ver_restart;
    for (int i = soccer_side; i < soccer_men; ++i) {
        soccer.men[i].pos = way_on[0];
    }
    soccer.match.hud = 0;
    soccer.match.pk_board = 0;
}

// ten seconds; in a won match of the tournament until the losers have walked off, then the next
// team walks on. decomp2: futsal_gameover_main
void gameover_main(World& world) {
    Soccer& soccer = world.soccer;
    read_pads(world);
    plan_perform(world);
    move_all(world);
    const int winner = soccer_winner(soccer);
    perform_poses(soccer, winner, soccer.state.mode == 1 && winner == 1);
    if (soccer.state.mode == 1 && winner == 0 && soccer.state.round < 3) {
        if (soccer.state.timer >= 1200 || soccer_team_at(soccer, way_off[4], 1 - winner, 2.0f)) {
            next_round(world);
        }
        return;
    }
    if (skip_pressed(soccer, -1) && soccer.state.timer < 540) {
        soccer.state.timer = 540;
    }
    if (soccer.state.timer >= 600) {
        soccer.state.next_state = SoccerStage::commend;
    }
}

// the tournament's next team walks on, 20 seconds at most. decomp2: futsal_ver_restart_main
void ver_restart_main(World& world) {
    Soccer& soccer = world.soccer;
    plan_versus(world);
    move_all(world);
    for (const SoccerMan& man : soccer.men) {
        if ((absf(man.pos.x) > 14.174999f || absf(man.pos.z) > 7.4249997f || man.move != SoccerMove::stop) &&
            soccer.state.timer <= 1200) {
            return;
        }
    }
    soccer.state.next_state = SoccerStage::versusdisp;
}

// the winners' ceremony: the winning team in a row on the podium in its colour (the computer's
// team beaten: the player's, slumped), then A goes on and a second later back to the menu.
// decomp2: futsal_commend_init, futsal_commend_main
void commend_main(World& world) {
    Soccer& soccer = world.soccer;
    SoccerState& state = soccer.state;
    if (state.timer == 0) {
        soccer.match.hud = 0;
        soccer.match.pk_board = 0;
        int winner = soccer_winner(soccer);
        const bool lost = soccer.match.com[winner & 1] != 0;
        if (lost) {
            winner = 1 - winner;
        }
        // the keeper (the fifth) in the middle
        static constexpr int slot_of[soccer_side] = {0, 1, 3, 4, 2};
        std::int8_t chara[soccer_side];
        std::int8_t rank[soccer_side];
        for (int k = 0; k < soccer_side; ++k) {
            const SoccerMan& man = soccer.men[static_cast<std::size_t>((winner & 1) * soccer_side + k)];
            chara[slot_of[k]] = static_cast<std::int8_t>(chara_of(soccer, man));
            rank[slot_of[k]] = static_cast<std::int8_t>(lost ? 3 : 0);
        }
        start_commend(world, chara, rank, 4);
        add_commend_ape(world, chara[4], rank[4], 0);
        commend_message(world, lost ? commend_you_lose : winner == 0 ? commend_1p_wins : commend_1p_wins + 1);
        commend_in_row(world, winner & 1, !lost);
        commend_place(world, {0, 1, 0}, 0);
        world.commend.fade_in = 30;
        world.commend.white_in = 1;
        commend_way_out(world, 121, 0xD1, 60, true);
    }
    read_pads(world);
    // two computers: nobody presses
    const bool nobody = soccer.match.com[0] && soccer.match.com[1];
    if (nobody && state.timer > 600 && world.commend.out == 0 && commend_visits_done(world.commend)) {
        world.commend.out = world.commend.fade_out;
        add_cue(world, CueKind::commend, world.leader, 0xD1, {});
    }
    if (step_commend(world)) {
        go_to_menu(world);
    }
}
