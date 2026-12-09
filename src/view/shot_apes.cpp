// Monkey Shot's apes: in the intro gathered in their balls (motion 23, from shooting_mode.c sh_state_perf
// and sh_state_perf2), and in the results standing before the camera with their guns, in a pose by their
// lives (RESULT) and a new one when the tally moves on (RESULT2).
// decomp2: shooting_ball.c sh_ball_result, shooting_mode.c sh_state_result and sh_state_result2,
// shooting_disp.c sh_draw_guns
#include "view/shot_view.hpp"

#include "view/ball.hpp"

#include "formats/motion.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"

#include <algorithm>

static constexpr int guns_scene = 23; // "guns"
static constexpr int left_hand = 8, right_hand = 12;

static bool showing_results(const MonkeyShot& shot) {
    return shot.started != 0 && (shot.phase == ShotPhase::result || shot.phase == ShotPhase::result2);
}

static bool in_intro(const MonkeyShot& shot) {
    return shot.started != 0 && (shot.phase == ShotPhase::intro || shot.phase == ShotPhase::intro2);
}

static int chara_of(const World& world, int player) {
    return world.players[static_cast<std::size_t>(player)].monkey & 3;
}

void read_shot_apes_ahead(const ShotView& view, SetsAhead& ahead, const Disc& disc2, const World& world) {
    for (int i = 0; i < max_players; ++i) {
        if (world.shot.gunners[static_cast<std::size_t>(i)].in &&
            !view.ape_files[static_cast<std::size_t>(chara_of(world, i))].loaded) {
            read_ape_ahead(ahead, disc2, chara_of(world, i), guns_scene, false);
        }
    }
}

void load_shot_apes(ShotView& view, SetsAhead& ahead, const Disc& disc2, Renderer& renderer, const World& world) {
    if (!showing_results(world.shot) && !in_intro(world.shot)) {
        return;
    }
    for (int i = 0; i < max_players; ++i) {
        ApeCharacter& files = view.ape_files[static_cast<std::size_t>(chara_of(world, i))];
        if (world.shot.gunners[static_cast<std::size_t>(i)].in) {
            take_ape(ahead, files, disc2, renderer, chara_of(world, i), guns_scene, false);
        }
    }
}

// decomp2: fn_1_113614, fn_1_11360C, fn_1_1132D0: a state's motion from a random frame
static void pose(ShotView& view, Ape& ape, const ApeCharacter& files, int state, int sub) {
    view.ape_luck = view.ape_luck * 1103515245u + 12345u;
    const int frames = std::max(static_cast<int>(ape_motion_frames(ape, files, 0, state, sub)), 1);
    ape_ask_frame(ape, static_cast<float>((view.ape_luck >> 16 & 0x7FFF) % static_cast<std::uint32_t>(frames)));
    ape_ask(ape, files, 0, state, sub);
}

static Quat yaw_quat(Angle yaw) {
    Mtx m = identity();
    rotate_y(m, yaw);
    return to_quat(m);
}

// decomp2: sh_state_perf, sh_state_perf2: motion 23's state 0, sub 1 at 10 s before PERF's end and again
// at PERF2's start, sub 2 once sub 1 has played
static void step_intro_apes(ShotView& view, const World& world, ShotPhase was, int was_steps) {
    const MonkeyShot& shot = world.shot;
    for (int i = 0; i < max_players; ++i) {
        Ape& ape = view.apes[static_cast<std::size_t>(i)];
        const ApeCharacter& files = view.ape_files[static_cast<std::size_t>(chara_of(world, i))];
        if (!shot.gunners[static_cast<std::size_t>(i)].in || !files.loaded || files.first < 0) {
            ape.used = false;
            continue;
        }
        const Quat facing = yaw_quat(shot.intro_yaw[static_cast<std::size_t>(i)]);
        if (!ape.used || ape.chara != chara_of(world, i) || (was != ShotPhase::intro && shot.phase == ShotPhase::intro)) {
            start_ape(ape, files, i % 4);
            ape_ask(ape, files, 0, 0, 0);
            ape_ask_blend(ape, 0);
            ape.facing = facing;
        }
        if (shot.phase == ShotPhase::intro && was_steps > 600 && shot.phase_steps <= 600) {
            ape_ask(ape, files, 0, 0, 1);
        }
        if (shot.phase == ShotPhase::intro2 && was != ShotPhase::intro2) {
            ape_ask(ape, files, 0, 0, 1);
        }
        if (ape_in_sub(ape, 1) && (ape.flags & 0x2000)) {
            ape_ask(ape, files, 0, 0, 2);
        }
        ape.last_facing = ape.facing;
        ape.facing = facing;
        step_ape(ape, files);
    }
}

void step_shot_apes(ShotView& view, const World& world) {
    const MonkeyShot& shot = world.shot;
    const ShotPhase was = view.ape_phase;
    const int was_steps = view.ape_steps;
    view.ape_phase = shot.phase;
    view.ape_steps = shot.phase_steps;
    if (in_intro(shot)) {
        step_intro_apes(view, world, was, was_steps);
        return;
    }
    if (!showing_results(shot)) {
        return;
    }
    if (was == ShotPhase::intro || was == ShotPhase::intro2) {
        for (Ape& ape : view.apes) {
            ape.used = false; // the results start their own
        }
    }
    for (int i = 0; i < max_players; ++i) {
        const Gunner& gunner = shot.gunners[static_cast<std::size_t>(i)];
        Ape& ape = view.apes[static_cast<std::size_t>(i)];
        const ApeCharacter& files = view.ape_files[static_cast<std::size_t>(chara_of(world, i))];
        if (!gunner.in || !files.loaded || files.first < 0) {
            ape.used = false;
            continue;
        }
        const bool lost = gunner.lives <= 0;
        if (!ape.used || ape.chara != chara_of(world, i)) {
            start_ape(ape, files, i % 4);
            pose(view, ape, files, lost ? 8 : 7, lost ? 0 : 2); // decomp2: sh_state_result
        }
        if (shot.phase == ShotPhase::result2 && was != ShotPhase::result2) {
            pose(view, ape, files, lost ? 8 : 7, lost ? 1 : 4); // decomp2: sh_state_result2
        }
        step_ape(ape, files);
    }
}

// decomp2: sh_ball_result's places before the camera, by how many play (ours past four: in a wider row)
static Vec3 result_place(int slot, int count) {
    static constexpr Vec3 one[1] = {{1.15f, 0.9f, -5.0f}};
    static constexpr Vec3 two[2] = {{0.43f, 0.9f, -5.0f}, {1.51f, 0.9f, -5.0f}};
    static constexpr Vec3 three[3] = {{0.1f, 0.9f, -5.0f}, {1.13f, 0.9f, -5.0f}, {2.2f, 0.9f, -5.0f}};
    static constexpr Vec3 four[4] = {{-0.6f, 1.0f, -6.0f}, {0.68f, 1.0f, -6.0f}, {2.03f, 1.0f, -6.0f}, {3.29f, 1.0f, -6.0f}};
    switch (count) {
    case 1: return one[0];
    case 2: return two[slot & 1];
    case 3: return three[std::min(slot, 2)];
    case 4: return four[slot & 3];
    default: break;
    }
    const float step = 7.0f / static_cast<float>(count);
    return {-2.2f + step * (static_cast<float>(slot) + 0.5f), 1.2f, -8.0f};
}

// decomp2: sh_ball_perf's ball: shown, turned 0x2000 on x and 0x4000 on y, the ape inside it
static void draw_intro_apes(const ShotView& view, const Ball2Models& balls, const World& last, const World& world,
                            float part, Scene& scene) {
    const MonkeyShot& shot = world.shot;
    for (int i = 0; i < max_players; ++i) {
        const Ape& ape = view.apes[static_cast<std::size_t>(i)];
        const ApeCharacter& files = view.ape_files[static_cast<std::size_t>(chara_of(world, i))];
        if (!shot.gunners[static_cast<std::size_t>(i)].in || !ape.used || !files.loaded) {
            continue;
        }
        const Vec3 now = shot.intro_pos[static_cast<std::size_t>(i)];
        const Vec3 was = last.shot.started == shot.started ? last.shot.intro_pos[static_cast<std::size_t>(i)] : now;
        const Vec3 pos = was + (now - was) * part;
        draw_ape(ape, files, multiply(translation(pos), to_mtx(slerp(ape.last_facing, ape.facing, part))), part, scene);
        BallLook shell;
        shell.place = translation(pos);
        rotate_y(shell.place, 0x4000);
        rotate_x(shell.place, 0x2000);
        shell.colour = world.players[static_cast<std::size_t>(i)].ball_colour % ball_colours;
        draw_ball2(balls, shell, 0, scene); // decomp2: ball_draw, the ball's kind 0
    }
}

void draw_shot_apes(const ShotView& view, const Ball2Models& balls, const World& last, const World& world, float part,
                    Scene& scene) {
    const MonkeyShot& shot = world.shot;
    if (in_intro(shot)) {
        draw_intro_apes(view, balls, last, world, part, scene);
        return;
    }
    if (!showing_results(shot)) {
        return;
    }
    // the gun's place in the hand by character; [4] GonGon's, left handed
    static constexpr Vec3 gun_pos[5] = {{0.6f, 0.1f, -0.3f}, {0.4f, 0.2f, -0.3f}, {0.2f, 0.2f, -0.2f},
                                        {0.9f, 0.5f, -0.2f}, {0.83f, 0.39f, 0.11f}};
    static constexpr int gun_turn_x[5] = {0, -3, 7, 1, 0};
    static constexpr int gun_turn_y[5] = {0, 2, 35, -2, 0};
    int count = 0;
    for (const Gunner& gunner : shot.gunners) {
        count += gunner.in;
    }
    int slot = 0;
    for (int i = 0; i < max_players; ++i) {
        if (!shot.gunners[static_cast<std::size_t>(i)].in) {
            continue;
        }
        const Ape& ape = view.apes[static_cast<std::size_t>(i)];
        const int chara = chara_of(world, i);
        const ApeCharacter& files = view.ape_files[static_cast<std::size_t>(chara)];
        const Vec3 pos = shot_to_world(shot, result_place(slot++, count));
        if (!ape.used || !files.loaded) {
            continue;
        }
        Mtx turn = identity();
        rotate_y(turn, static_cast<Angle>(arc_tangent(shot.eye.x - pos.x, shot.eye.z - pos.z) + 0x8000));
        const Mtx place = multiply(translation(pos), turn);
        draw_ape(ape, files, place, part, scene);
        const ModelId gun = view.gun;
        if (gun < 0) {
            continue;
        }
        const int g = chara == 3 ? 4 : chara;
        Mtx m = ape_bone_place(ape, place, chara == 3 ? left_hand : right_hand, part);
        scale(m, {0.1f, 0.1f, 0.1f});
        translate(m, gun_pos[g]);
        rotate_y(m, degrees(static_cast<float>(gun_turn_y[g])));
        rotate_x(m, degrees(static_cast<float>(gun_turn_x[g])));
        if (chara == 2) {
            scale(m, {0.6f, 0.6f, 0.6f});
        }
        ModelDraw& draw = scene.models.emplace_back();
        draw.model = gun;
        draw.transform = m;
        draw.sort = Sort::translucent;
        draw.colour = {1, 1, 1, 1};
    }
}
