// Game 2's billiards: an ape in every ball, the shooter's in the cue ball, made again each turn;
// standing ready in the balls to hit, the shot by power, rolling with its ball and turning back
// upright, cheering at a rack won and sulking at a foul; the cue in the shooter's hands.
// decomp2: mini_billiards.c bil_make_apes, mini_billiards_6.c (fn_6_2D264, fn_6_2CA60,
// bil_ape_keep_upright, fn_6_2C670), mini_billiards_4.c bil_draw
#include "view/billiards_view.hpp"

#include "formats/motion.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"

#include <algorithm>

static constexpr int common = 0;
static constexpr int bill = 17;      // the "bill" scene
static constexpr int right_hand = 12;
static constexpr int cue_model2 = 0xD; // m_bill2.gma's
static constexpr std::uint32_t standing = 1, motion_ended = 0x2000;

void read_pool_apes_ahead(SetsAhead& ahead, const Disc& disc2) {
    for (int chara = 0; chara < 4; ++chara) {
        read_ape_ahead(ahead, disc2, chara, bill, true);
    }
}

bool put_up_pool_ape(BilliardsView& view, SetsAhead& ahead, const Disc& disc2, Renderer& renderer) {
    for (int chara = 0; chara < 4; ++chara) {
        ApeCharacter& files = view.ape_files[static_cast<std::size_t>(chara)];
        if (!files.loaded) {
            take_ape(ahead, files, disc2, renderer, chara, bill, true);
            return true;
        }
    }
    return false;
}

void load_pool_apes(BilliardsView& view, SetsAhead& ahead, const Disc& disc2, Renderer& renderer) {
    for (int chara = 0; chara < 4; ++chara) {
        ApeCharacter& files = view.ape_files[static_cast<std::size_t>(chara)];
        take_ape(ahead, files, disc2, renderer, chara, bill, true);
    }
}

static int shooter_chara(const World& world, int shooter) {
    const Ball& ball = world.balls[static_cast<std::size_t>(std::clamp(shooter, 0, max_balls - 1))];
    return world.players[ball.player % max_players].monkey % 4;
}

static int shooter_shirt(const World& world, int shooter) {
    return world.balls[static_cast<std::size_t>(std::clamp(shooter, 0, max_balls - 1))].player % 4;
}

// the shooter whose cue ball it is, -1 a numbered ball
static int owner(const Billiards& billiards, int ball) {
    if (in_lag(billiards)) {
        return ball < 2 ? lag_shooter(billiards, ball) : -1; // each side's first player
    }
    if (billiards.phase == PoolPhase::ladder_intro) {
        return intro_shooter(billiards, ball);
    }
    for (int s = 0; s < max_shooters; ++s) {
        if (billiards.shooters[s].in && (billiards.together || s == billiards.up) && cue_ball_of(billiards, s) == ball) {
            return s;
        }
    }
    return -1;
}

// decomp2: bil_make_apes: the shooter's character in the cue ball and the rack's last ball, the rest
// spread over the others (over those the two players aren't, two playing)
static void pick_characters(const World& world, std::array<int, table_balls>& chara, std::array<int, table_balls>& shirt) {
    const Billiards& billiards = world.billiards;
    chara.fill(-1);
    shirt.fill(0);
    const int count = billiards.numbered + 1;
    const int up = billiards.together ? -1 : billiards.up;
    const int up_chara = up >= 0 ? shooter_chara(world, up) : -1;
    int other_chara = -1, players = 0;
    for (int s = 0; s < max_shooters; ++s) {
        if (billiards.shooters[s].in) {
            players += 1;
            other_chara = s != up && other_chara < 0 ? shooter_chara(world, s) : other_chara;
        }
    }
    // decomp2: bil_make_apes in the lag and the ladder's intro: one per player
    if (in_lag(billiards) || billiards.phase == PoolPhase::ladder_intro) {
        for (int side = 0; side < 4; ++side) {
            const int s = owner(billiards, side);
            if (s >= 0) {
                chara[static_cast<std::size_t>(side)] = shooter_chara(world, s);
                shirt[static_cast<std::size_t>(side)] = shooter_shirt(world, s);
            }
        }
        return;
    }
    int counts[4] = {0, 0, 0, 0};
    int ch = 0;
    for (int i = 0; i < count && i < table_balls; ++i) {
        int c = 0;
        if (i == 0 && up < 0) {
            continue; // all at once: the cue balls are the shooters' own, below
        }
        if (up >= 0 && (i == 0 || i == count - 1)) {
            c = up_chara;
        } else if (count == 16) {
            ch = (ch + 1) & 3;
            counts[ch] += 1;
            c = ch;
        } else if (players == 2 && up_chara >= 0) {
            do {
                ch = (ch + 1) & 3;
                counts[ch] += 1;
            } while (ch == up_chara || ch == other_chara);
            c = ch;
        } else {
            c = i & 3;
            counts[c] += 1;
        }
        chara[static_cast<std::size_t>(i)] = c;
        shirt[static_cast<std::size_t>(i)] = i == 0 ? shooter_shirt(world, up) : std::max(counts[c] - 1, 0);
    }
    if (billiards.together) {
        for (int s = 0; s < max_shooters; ++s) {
            const int ball = cue_ball_of(billiards, s);
            if (billiards.shooters[s].in && ball >= 0 && ball < table_balls) {
                chara[static_cast<std::size_t>(ball)] = shooter_chara(world, s);
                shirt[static_cast<std::size_t>(ball)] = shooter_shirt(world, s);
            }
        }
    }
}

// the side's group is all down (eight-ball)
static bool group_cleared(const Billiards& billiards, int team) {
    const bool solids = billiards.solids_team == team;
    for (int i = solids ? 1 : 9; i <= (solids ? 7 : 15); ++i) {
        if (billiards.balls[static_cast<std::size_t>(i)].state != 0) {
            return false;
        }
    }
    return billiards.solids_team < 2;
}

// decomp2: fn_6_2CA60's first case: a ball the shooter may hit stands ready
static bool ball_to_hit(const Billiards& billiards, int ball) {
    if (billiards.rule != PoolRule::eight) {
        return billiards.target == ball;
    }
    const int team = billiards.up_team;
    return (billiards.solids_team == 2 && ball != 8 && ball != 0) || (ball == 8 && group_cleared(billiards, team)) ||
           (ball != 8 && ball != 0 && billiards.solids_team == team && ball < 8) ||
           (billiards.solids_team != team && ball >= 8);
}

// decomp2: mini_billiards.c state 21 (0x80000 on the cue ball's ape): while the shot rolls, the
// shooter cheers at a win on its way: the 9 down after a fair first hit, the 8 by the called pocket,
// rotation's points past 60
static bool good_shot(const Billiards& billiards) {
    switch (billiards.rule) {
    case PoolRule::nine:
    case PoolRule::japan_nine:
        return billiards.first_hit == billiards.target && billiards.balls[9].state != 1;
    case PoolRule::eight: {
        const int pocket = billiards.called_pocket;
        const Vec3 eight = billiards.balls[8].pos;
        return billiards.balls[8].state != 1 && billiards.target == 8 && pocket >= 0 && pocket < 6 &&
               sum_of_squares(eight.x - pockets[static_cast<std::size_t>(pocket)].pos.x,
                              eight.z - pockets[static_cast<std::size_t>(pocket)].pos.z) < 9.0f;
    }
    case PoolRule::rotation: {
        const int team = billiards.up_team & 1;
        const int points = billiards.shot_points + billiards.team_points[static_cast<std::size_t>(team)];
        return points > 60 || (points == 60 && billiards.team_points[static_cast<std::size_t>(1 - team)] == 60);
    }
    default:
        return false;
    }
}

static bool aiming(const Billiards& billiards) {
    if (billiards.phase != PoolPhase::aim) {
        return false;
    }
    const CueState state = billiards.shooters[billiards.up % max_shooters].state;
    return state == CueState::place || state == CueState::aim || state == CueState::top || state == CueState::power;
}

static Quat yaw_toward(Vec3 from, Vec3 to) {
    Mtx m = identity();
    rotate_y(m, static_cast<Angle>(arc_tangent(to.x - from.x, to.z - from.z) + 0x8000));
    return to_quat(m);
}

// decomp2: bil_ape_keep_upright: turned with its ball, and back toward upright while it turns slowly
static Mtx keep_upright(const Quat& facing, const Quat& spin) {
    Mtx a = multiply(to_mtx(spin), to_mtx(facing));
    normalize_axes(a);
    if (spin.w < 0.9941f) {
        return a;
    }
    Vec3 up = inverse_vector(a, {0, 1, 0});
    const float tilt = 1 - dot(up, Vec3{0, 1, 0}) / std::max(length(up), 0.0001f);
    Quat q = tilt > 0.01f ? quat_from_axis(cross(Vec3{0, 1, 0}, up), 0x38E) : quat_between({0, 1, 0}, up);
    normalize(q);
    Mtx out = multiply(a, to_mtx(q));
    normalize_axes(out);
    return out;
}

// decomp2: fn_6_2C670: turned toward where its ball rolls; how fast its walk goes
static float turn_to_roll(Mtx& a, const TableBall& ball, bool rolling) {
    Vec3 way = {ball.vel.x, 0, ball.vel.z};
    if (length(way) < 0.00027777778f) {
        return 0;
    }
    normalize(way);
    way = inverse_vector(a, way);
    Quat q;
    if (way.z > -0.992f) {
        Vec3 side = {0, 0, -1};
        const float d = dot(side, way);
        if (d >= 0.9999999f || d <= -0.9999999f) {
            side = {1, 0, 0};
        }
        q = quat_from_axis(cross(side, way), 0x2D8);
    } else {
        q = quat_between({0, 0, -1}, way);
    }
    a = multiply(a, to_mtx(q));
    normalize_axes(a);
    // the half turn's reach on the up axis: how fast the ball turns
    const Mtx spin = to_mtx(ball.spin);
    const Vec3 y = transform_vector(spin, {0, 1, 0});
    const float speed = 0.5f * length(y - Vec3{0, 1, 0});
    return rolling ? 3.0f * (1.5f * speed) : 0.0f;
}

static int walk_sub(float speed) {
    static constexpr float from[11] = {0.25f, 0.2f, 0.15f, 0.1f, 0.075f, 0.06f, 0.05f, 0.04f, 0.03f, 0.02f, 0.01f};
    for (int i = 0; i < 11; ++i) {
        if (speed > from[i]) {
            return 11 - i;
        }
    }
    return 0;
}

// decomp2: fn_6_2CA60
static void pose(BilliardsView& view, Ape& ape, const ApeCharacter& files, const World& world, int ball, float speed,
                 bool cheer, bool sulk) {
    const Billiards& billiards = world.billiards;
    if (ape_in_state(ape, bill, 0) && !(ape.flags & motion_ended)) {
        return;
    }
    const int shooter = owner(billiards, ball);
    const Shooter* cue = shooter >= 0 ? &billiards.shooters[shooter] : nullptr;
    std::uint8_t& stroked = view.ape_stroked[static_cast<std::size_t>(ball)];
    const bool stroke = cue != nullptr && cue->state == CueState::stroke;
    if (aiming(billiards) && ball_to_hit(billiards, ball)) {
        ape_ask(ape, files, bill, 1, 0);
    } else if (cheer) {
        const int racks = cue != nullptr ? cue->racks : 0;
        const int sub = billiards.phase == PoolPhase::rack_won ? (cue != nullptr ? racks % 5 * 2 : 0) : 10;
        ape_ask(ape, files, common, 7, sub);
    } else if (ape_in_state(ape, bill, 0)) {
        ape_ask(ape, files, common, 6, 0);
    } else if (billiards.phase == PoolPhase::replay && cue != nullptr && speed > 0) {
        // the replay's shooter rolls curled up (0x800000). decomp2: fn_6_2AFE0, fn_6_2CA60
        if (!ape_in_state(ape, common, 6)) {
            ape_ask(ape, files, common, 6, 0);
        }
    } else if (billiards.phase == PoolPhase::lag_shot && cue != nullptr && !stroked) {
        // decomp2: fn_6_2CA60: ball 0 by the shot's power, ball 1 by its own steps
        const float power = cue->power;
        const int sub = ball == 0 ? (power < 0.3f ? 3 : power < 0.5f ? 2 : power < 0.9f ? 1 : 0)
                                  : (power < 0.5f ? 3 : power < 0.9f ? 2 : 1);
        ape_ask(ape, files, bill, 0, sub);
        stroked = 1;
    } else if (stroke && !stroked) {
        const float power = cue->power;
        const int sub = power < 0.3f ? 3 : power < 0.5f ? 2 : (cue->power_shot == 0 && power < 0.9f) || (cue->power_shot != 0 && power < 0.7f) ? 1 : 0;
        ape_ask(ape, files, bill, 0, sub);
        stroked = 1;
    } else if (sulk) {
        ape_ask(ape, files, common, 8, 0);
    } else if (ape.flags & standing) {
        ape_ask(ape, files, common, 1, 0);
    } else {
        ape_ask(ape, files, common, 2, walk_sub(speed));
    }
    if (!stroke && billiards.phase != PoolPhase::lag_shot) {
        stroked = 0;
    }
}

bool pool_ape_shown(const BilliardsView& view, const World& world, int ball) {
    return world.billiards.game == Game::two && view.ape_chara[static_cast<std::size_t>(ball)] >= 0 &&
           view.apes[static_cast<std::size_t>(ball)].used;
}

// decomp2: fn_6_2D264, after every world step
void step_pool_apes(BilliardsView& view, const World& world) {
    if (world.screen != Screen::billiards || world.billiards.game != Game::two) {
        view.apes_started = false;
        return;
    }
    if (view.apes_started && view.apes_tick == world.tick) {
        return;
    }
    const Billiards& billiards = world.billiards;
    // a turn's start makes them all again (bil_start_turn), as a rack's
    const bool new_turn = !view.apes_started || (billiards.phase == PoolPhase::aim && view.apes_phase != PoolPhase::aim) ||
                          (billiards.phase == PoolPhase::lag && view.apes_phase != PoolPhase::lag) ||
                          (billiards.phase == PoolPhase::ladder_intro && view.apes_phase != PoolPhase::ladder_intro) ||
                          billiards.racks_played != view.apes_racks || billiards.shot_count < view.apes_shots;
    const bool rack_won_now = billiards.phase == PoolPhase::rack_won && view.apes_phase != PoolPhase::rack_won;
    view.apes_started = true;
    view.apes_tick = world.tick;
    view.apes_phase = billiards.phase;
    view.apes_racks = billiards.racks_played;
    view.apes_shots = billiards.shot_count;
    std::array<int, table_balls> chara, shirt;
    pick_characters(world, chara, shirt);
    const bool rolling = billiards.phase == PoolPhase::roll || billiards.phase == PoolPhase::shot_end ||
                         billiards.phase == PoolPhase::lag_roll || billiards.phase == PoolPhase::replay;
    for (int i = 0; i < table_balls; ++i) {
        const std::size_t at = static_cast<std::size_t>(i);
        Ape& ape = view.apes[at];
        const TableBall& ball = billiards.balls[at];
        const int c = chara[at];
        if (c < 0 || !view.ape_files[static_cast<std::size_t>(c)].loaded || view.ape_files[static_cast<std::size_t>(c)].first < 0) {
            ape.used = false;
            view.ape_chara[at] = -1;
            continue;
        }
        const ApeCharacter& files = view.ape_files[static_cast<std::size_t>(c)];
        const bool fresh = new_turn || !ape.used || view.ape_chara[at] != c || view.ape_shirt[at] != shirt[at];
        if (fresh) {
            start_ape(ape, files, shirt[at]);
            view.ape_chara[at] = c;
            view.ape_shirt[at] = shirt[at];
            view.ape_stroked[at] = 0;
        }
        if (ball.state == 0) {
            continue;
        }
        ape.last_facing = ape.facing;
        ape.flags &= ~0x13u;
        if (sum_of_squares(ball.vel.x, ball.vel.z) + ball.vel.y * ball.vel.y < 3e-06f ||
            (billiards.phase != PoolPhase::roll && billiards.phase != PoolPhase::rack_end &&
             billiards.phase != PoolPhase::lag_roll && billiards.phase != PoolPhase::replay)) {
            ape.flags |= standing;
        }
        const bool cue_ball = owner(billiards, i) >= 0;
        float speed = 0;
        view.ape_to_camera[at] = 0;
        if (billiards.phase == PoolPhase::ladder_intro) {
            view.ape_to_camera[at] = 1; // they face the eye. decomp2: mini_billiards_6.c's apes in state 8
        } else if (fresh && in_lag(billiards)) {
            ape.facing = yaw_toward(ball.pos, ball.pos + Vec3{1, 0, 0}); // down the table
        } else if (fresh || (billiards.phase == PoolPhase::rack_won && !cue_ball)) {
            // toward the ball to hit, or the cue ball
            const int toward = cue_ball ? (billiards.target != 0 ? billiards.target : key_ball(billiards))
                                        : (billiards.together ? i : 0);
            const Vec3 to = billiards.balls[static_cast<std::size_t>(std::clamp(toward, 0, table_balls - 1))].pos;
            ape.facing = toward == i ? ape.facing : yaw_toward(ball.pos, to);
        } else if ((cue_ball && (billiards.phase == PoolPhase::foul || billiards.phase == PoolPhase::rack_won)) ||
                   (billiards.phase == PoolPhase::rack_end && (ape.flags & standing))) {
            view.ape_to_camera[at] = 1;
        } else {
            Mtx a = keep_upright(ape.facing, ball.spin);
            speed = turn_to_roll(a, ball, rolling);
            ape.facing = to_quat(a);
            normalize(ape.facing);
        }
        if (fresh) {
            ape.last_facing = ape.facing;
        }
        // a rack won: the shooter cheers (or sulks, the 8 down early), the balls left on the table cheer
        const bool eight_lost = billiards.rule == PoolRule::eight && billiards.eight_early != 0;
        const bool shooter_ball = cue_ball && owner(billiards, i) == billiards.up;
        // the lag's winner cheers while the result shows. decomp2: bil_update state 12
        const bool lag_cheer = billiards.phase == PoolPhase::lag_result && i < 2 && lag_winner(billiards) == i;
        const bool cheer = (rack_won_now && (!cue_ball || !eight_lost)) || lag_cheer ||
                           (shooter_ball && billiards.phase == PoolPhase::roll && good_shot(billiards));
        const bool sulk = cue_ball && (billiards.phase == PoolPhase::foul || (billiards.phase == PoolPhase::rack_won && eight_lost));
        pose(view, ape, files, world, i, speed, cheer, sulk);
        // the replay's last view stands still at its end. decomp2: fn_6_2B810 (skelanim speed 0)
        if (billiards.phase != PoolPhase::replay || billiards.replay_frame <= billiards.replay_end) {
            step_ape(ape, files);
        }
        ape.pos = ball.pos;
    }
}

// decomp2: bil_draw: the cue in the shooter's right hand through the shot
static Mtx cue_place(const Ape& ape, const Mtx& place, float part) {
    static constexpr Vec3 offsets[4] = {{0.055f, 0.02f, -0.025f}, {0.055f, 0.02f, -0.025f}, {0.04f, -0.12f, -0.02f},
                                        {0.09f, 0.04f, -0.03f}};
    const int c = ape.chara & 3;
    Mtx at = place;
    if (c == 3) {
        translate(at, {0, 0.02f, 0}); // ape_bone_place goes down 0.12; the original 0.1 for this one
    }
    Mtx m = ape_bone_place(ape, at, right_hand, part);
    translate(m, offsets[c]);
    scale(m, {0.1f, 0.1f, 0.1f});
    rotate_y(m, -0x4000);
    rotate_x(m, 0x4000);
    return m;
}

void draw_pool_apes(const BilliardsView& view, const World& last, const World& world, float part, Scene& scene) {
    if (world.billiards.game != Game::two) {
        return;
    }
    const Billiards& billiards = world.billiards;
    const Vec3 eye = inverse_point(scene.camera, {0, 0, 0});
    for (int i = 0; i < table_balls; ++i) {
        const std::size_t at = static_cast<std::size_t>(i);
        const TableBall& ball = billiards.balls[at];
        if (ball.state == 0 || !pool_ape_shown(view, world, i)) {
            continue;
        }
        const Ape& ape = view.apes[at];
        const ApeCharacter& files = view.ape_files[static_cast<std::size_t>(view.ape_chara[at])];
        const TableBall& before = last.screen == Screen::billiards ? last.billiards.balls[at] : ball;
        const bool jumped = before.state == 0 || length(ball.pos - before.pos) > 4;
        const Vec3 pos = jumped ? ball.pos : before.pos + (ball.pos - before.pos) * part;
        const Quat facing = view.ape_to_camera[at] ? yaw_toward(pos, eye) : slerp(ape.last_facing, ape.facing, part);
        const Mtx place = multiply(translation(pos), to_mtx(facing));
        draw_ape(ape, files, place, part, scene);
        const int shooter = owner(billiards, i);
        if (shooter >= 0 && billiards.shooters[shooter].state == CueState::stroke && view.first2 >= 0) {
            ModelDraw& draw = scene.models.emplace_back();
            draw.model = view.first2 + cue_model2;
            draw.transform = cue_place(ape, place, part);
            draw.sort = Sort::translucent;
            draw.colour = {1, 1, 1, 1};
        }
    }
}
