// Monkey Shot's effects from the world's cues: hit bursts, puffs where enemies fire, sparks, the
// boss's sparks, rays, gathering ring and shock ring, and the camera's shake. decomp2: shooting_effect.c
// The pop-ups on the screen are in shot_effects_screen.cpp.
#include "view/shot_effects.hpp"

#include "math/mtx.hpp"
#include "view/draw.hpp"

#include <algorithm>
#include <cmath>

static constexpr int hit_steps = 16, puff_steps = 60;
static constexpr std::size_t max_fx = 300; // decomp2: SH_EFFECT_COUNT

float shot_fx_random01(std::uint32_t& seed) {
    seed = seed * 1103515245u + 12345u;
    return static_cast<float>((seed >> 8) & 0xFFFF) / 65536.0f;
}

static void add(ShotView& view, ShotFx fx) {
    if (view.fx.size() < max_fx) {
        view.fx.push_back(fx);
    }
}

// decomp2: sh_effect_make(SH_EFFECT_SPARK): fewer the more there are playing
static void add_sparks(ShotView& view, const World& world, Vec3 pos, int player) {
    int playing = 0;
    for (const Gunner& gunner : world.shot.gunners) {
        playing += gunner.in ? 1 : 0;
    }
    const int count = playing <= 1 ? 20 : playing == 2 ? 10 : playing == 3 ? 6 : 5;
    for (int i = 0; i < count; ++i) {
        ShotFx fx{ShotFxKind::spark};
        fx.player = player;
        fx.pos = pos;
        // decomp2: sh_effect_spark_init
        fx.vel = {2 - 4 * shot_fx_random01(view.fx_seed), 2 - 4 * shot_fx_random01(view.fx_seed),
                  2 - 4 * shot_fx_random01(view.fx_seed)};
        fx.timer = static_cast<int>(0.3f * shot_fps + 0.05f * shot_fps * shot_fx_random01(view.fx_seed));
        fx.trail[0] = fx.trail[1] = fx.trail[2] = pos;
        add(view, fx);
    }
}

// decomp2: sh_effect_boss_spark_init, a hundred with random colours
static void add_boss_sparks(ShotView& view, const World& world, Vec3 pos) {
    for (int i = 0; i < 100; ++i) {
        ShotFx fx{ShotFxKind::boss_spark};
        fx.player = static_cast<int>(4 * shot_fx_random01(view.fx_seed)) & 3;
        fx.pos = pos;
        fx.vel = {20 - 40 * shot_fx_random01(view.fx_seed), 20 - 40 * shot_fx_random01(view.fx_seed),
                  20 - 40 * shot_fx_random01(view.fx_seed)};
        const float r = shot_fx_random01(view.fx_seed);
        fx.timer = world.shot.course == 1 ? static_cast<int>(shot_fps * 3 + 0.5f * shot_fps * r)
                                          : static_cast<int>(0.3f * shot_fps + 0.05f * shot_fps * r);
        fx.trail[0] = fx.trail[1] = fx.trail[2] = pos;
        add(view, fx);
    }
}

// decomp2: sh_effect_ray_init: a thin triangle out of the boss, turned at random
static void add_ray(ShotView& view, Vec3 pos) {
    ShotFx fx{ShotFxKind::ray};
    fx.timer = shot_fps * 100;
    fx.pos = pos;
    Vec3 a{300, 30 + static_cast<float>(static_cast<int>(32768 * shot_fx_random01(view.fx_seed)) % 10), 0};
    Vec3 b{300, -30 - static_cast<float>(static_cast<int>(32768 * shot_fx_random01(view.fx_seed)) % 10), 0};
    Mtx m = identity();
    rotate_z(m, static_cast<int>(-32768 + 65536 * shot_fx_random01(view.fx_seed)));
    rotate_y(m, static_cast<int>(-2048 + 4096 * shot_fx_random01(view.fx_seed)));
    fx.trail[0] = transform_vector(m, a) + pos;
    fx.trail[1] = transform_vector(m, b) + pos;
    add(view, fx);
}

// where a point is on the 640x480 screen from its middle, y up; false behind the camera
static bool screen_place(const MonkeyShot& shot, Vec3 pos, Vec3& out) {
    float x = 0, y = 0;
    if (!shot_on_screen(shot_to_camera(shot, pos), x, y)) {
        return false;
    }
    out = {x - 320, 240 - y, 0};
    return true;
}

// decomp2: sh_effect_score_init, sh_effect_score2_init
static void add_score(ShotView& view, const MonkeyShot& shot, const Cue& cue, bool weak) {
    ShotFx fx{weak ? ShotFxKind::score2 : ShotFxKind::score};
    if (!screen_place(shot, cue.pos, fx.vel)) {
        return;
    }
    fx.timer = weak ? shot_fps * 3 / 2 : shot_fps * 3;
    fx.player = cue.player;
    fx.points = shot_cue_points_of(cue.value);
    fx.big = (cue.value >> 5 & 1) != 0;
    fx.vel.y = std::min(fx.vel.y + 50, 200.0f);
    fx.vel.z = static_cast<float>(-120 - view.score_depth);
    view.score_depth = view.score_depth > 48 ? 0 : view.score_depth + 1;
    add(view, fx);
}

// the score flies to its player's corner. decomp2: sh_effect_score_draw's last second
static Vec3 score_corner(int player) {
    const float x = player % 2 == 1 ? 240.0f : -240.0f; // 120 * 2 (its x is doubled whatever the width)
    const float y = player % 4 >= 2 ? -212.0f : 212.0f;
    return {x, y, 0};
}

static void step_shake(ShotView& view, const ShotBoss& boss) {
    // decomp2: sh_boss_shake: shake_camera(0, 60, {0, 10, 0}) when the boss's shake starts
    if (boss.shake > view.last_shake) {
        view.shake_vel.y += 10;
        view.shake_timer = std::max(view.shake_timer, 60);
    }
    view.last_shake = boss.shake;
    view.shake_last = view.shake;
    if (view.shake_timer <= 0) {
        view.shake = view.shake_vel = {};
        return;
    }
    // decomp2: camera_shake_main: a spring back to nothing
    view.shake_vel = (view.shake_vel - view.shake * 0.75f) * 0.85f;
    view.shake = view.shake + view.shake_vel;
    view.shake_timer -= 1;
}

Vec3 shot_shake(const ShotView& view, float part) {
    return view.shake_last + (view.shake - view.shake_last) * part;
}

static void step_fx(ShotFx& fx, Vec3 moved) {
    switch (fx.kind) {
    case ShotFxKind::spark:
    case ShotFxKind::boss_spark:
        // decomp2: sh_effect_spark_main: a falling streak, its last places kept
        fx.trail[2] = fx.trail[1];
        fx.trail[1] = fx.trail[0];
        fx.trail[0] = fx.pos;
        fx.pos = fx.pos + fx.vel + moved;
        fx.vel.y -= 0.0408333f;
        fx.vel = fx.vel * 0.99f;
        break;
    case ShotFxKind::score:
    case ShotFxKind::score2:
        if (fx.timer < shot_fps) {
            const Vec3 to = score_corner(fx.player);
            fx.vel.x += (to.x - fx.vel.x) / 30;
            fx.vel.y += (to.y - fx.vel.y) / 30;
        }
        break;
    default:
        break;
    }
    fx.timer -= 1;
}

// decomp2: sh_effect_score_main adds a pop-up's points as it lands (shPlayers unk188), and
// shooting_disp.c counts them into the score shown 100, then 10, then the rest a step
static void count_in_scores(ShotView& view, const MonkeyShot& shot) {
    std::array<int, max_players> flying{};
    for (const ShotFx& fx : view.fx) {
        if ((fx.kind == ShotFxKind::score || fx.kind == ShotFxKind::score2) && fx.player >= 0 &&
            fx.player < max_players) {
            flying[static_cast<std::size_t>(fx.player)] += fx.big ? 2 * fx.points : fx.points;
        }
    }
    for (std::size_t i = 0; i < flying.size(); ++i) {
        int& shown = view.shown_score[i];
        const int landed = std::max(shot.gunners[i].score - flying[i], 0);
        if (shown > landed) {
            shown = landed;
            continue;
        }
        const int left = landed - shown;
        shown += left > 100 ? 100 : left > 10 ? 10 : left;
    }
}

void step_shot_effects(ShotView& view, const World& world) {
    if (world.screen != Screen::shot) {
        view.fx.clear();
        view.shown_score = {};
        view.shake = view.shake_last = view.shake_vel = {};
        view.shake_timer = view.last_shake = 0;
        return;
    }
    const MonkeyShot& shot = world.shot;
    // sparks move with the ride's camera; not in the boss's fight
    const Vec3 moved = shot.boss_on ? Vec3{} : shot.eye - view.last_eye;
    view.last_eye = shot.eye;
    for (std::size_t i = 0; i < view.fx.size();) {
        ShotFx& fx = view.fx[i];
        const bool old_kind = fx.kind == ShotFxKind::hit || fx.kind == ShotFxKind::puff;
        step_fx(fx, moved);
        if (old_kind ? fx.timer < 0 : fx.timer <= 0) {
            view.fx[i] = view.fx.back();
            view.fx.pop_back();
            continue;
        }
        ++i;
    }
    step_shake(view, shot.boss);
    for (int c = 0; c < std::min<int>(world.cue_count, static_cast<int>(world.cues.size())); ++c) {
        const Cue& cue = world.cues[static_cast<std::size_t>(c)];
        if (cue.kind != CueKind::shot) {
            continue;
        }
        const int what = cue.value & 0xFF;
        const int spin = static_cast<int>(65536 * shot_fx_random01(view.fx_seed));
        if ((cue.value & 0x1F) == shot_cue_points || (cue.value & 0x1F) == shot_cue_points2) {
            add_score(view, shot, cue, (cue.value & 0x1F) == shot_cue_points2);
        } else if (what == shot_cue_hit || what == shot_cue_kill || what == shot_cue_boss_hit) {
            // decomp2: the spark, then sh_effect_hit_init (type 1, big)
            add_sparks(view, world, cue.pos, cue.player);
            add(view, {ShotFxKind::hit, true, false, hit_steps, spin, cue.player, 0, cue.pos});
        } else if (what == shot_cue_boss_bounce) {
            add_sparks(view, world, cue.pos, cue.player);
        } else if (what == shot_cue_enemy_fire) {
            add(view, {ShotFxKind::puff, false, false, puff_steps, 0, cue.player, 0, cue.pos});
        } else if (what == shot_cue_fire && cue.player < max_players) {
            // decomp2: sh_gun_shoot: a ring out of the sight
            const Gunner& gunner = shot.gunners[cue.player];
            ShotFx fx{ShotFxKind::sight};
            fx.timer = shot_fps / 4;
            fx.player = cue.player;
            fx.vel = {static_cast<float>(gunner.site_x), static_cast<float>(gunner.site_y), 0};
            add(view, fx);
        } else if (what == shot_cue_wave) {
            ShotFx fx{ShotFxKind::wave};
            fx.timer = shot_fps;
            if (screen_place(shot, cue.pos, fx.vel)) {
                add(view, fx);
            }
        } else if (what == shot_cue_boss_explode) {
            // decomp2: sh_boss_dead: leo's shock ring, and a hundred sparks
            if (shot.boss.type == boss_leo) {
                add(view, {ShotFxKind::shock, false, false, shot_fps, 0, 0, 0, cue.pos});
            }
            add_boss_sparks(view, world, cue.pos);
        } else if (what == shot_cue_boss_gather) {
            view.fx.clear(); // decomp2: sh_effects_init, then the ring
            add(view, {ShotFxKind::gather, false, false, shot_fps, 0, 0, 0, cue.pos});
        } else if (what == shot_cue_boss_ray) {
            add_ray(view, cue.pos);
        }
    }
    count_in_scores(view, shot);
}

// a model facing the camera at `pos`: the view's turn undone (mathutil_mtxA_sq_from_identity)
Mtx shot_fx_facing(const Scene& scene, Vec3 pos, const Mtx& to_world) {
    return multiply(to_world, translation(transform_point(scene.camera, pos)));
}

void add_shot_fx(Scene& scene, ModelId model, const Mtx& m, float alpha, Colour tint, bool on_top) {
    ModelDraw& draw = scene.models.emplace_back();
    draw.model = model;
    draw.transform = m;
    draw.sort = Sort::all;
    draw.colour = {tint.r, tint.g, tint.b, alpha};
    draw.fog = false;
    draw.depth_write = false;
    draw.depth_test = !on_top;
}

// decomp2: sh_effect_spark_draw, sh_effect_boss_spark_draw: its last four places joined by eight
// beads a piece, the far end first; the boss's ten times the size and not over everything
static void draw_spark(const ShotView& view, const ShotFx& fx, const Mtx& to_world, Scene& scene) {
    const ShotFxModels& models = shot_fx_models[view.course];
    const int model = models.spark + (fx.player & 3);
    if (model >= view.model_count) {
        return;
    }
    const bool boss = fx.kind == ShotFxKind::boss_spark;
    const float k = boss ? 10.0f : 1.0f;
    const bool away = transform_point(scene.camera, fx.pos).z <= transform_point(scene.camera, fx.trail[0]).z;
    const Vec3 ends[4] = {fx.pos, fx.trail[0], fx.trail[1], fx.trail[2]};
    for (int s = 0; s < 3; ++s) {
        // away: head to tail, from 0.2; else tail to head, up to 0.2
        const Vec3 from = away ? ends[s] : ends[3 - s];
        const Vec3 to = away ? ends[s + 1] : ends[2 - s];
        const float size = k * (away ? 0.2f - 0.05f * static_cast<float>(s) : 0.1f + 0.05f * static_cast<float>(s));
        const float step = k * (away ? -0.05f : 0.05f);
        const Vec3 d = (to - from) * 0.125f;
        Vec3 pos = from;
        for (int i = 0; i < 8; ++i) {
            const float t = static_cast<float>(i) / 8;
            pos = pos + d;
            Mtx m = shot_fx_facing(scene, pos, to_world);
            scale(m, {size + step * t, size + step * t, 1});
            ModelDraw& draw = scene.models.emplace_back();
            draw.model = view.first + model;
            draw.transform = m;
            draw.sort = Sort::all;
            draw.fog = false;
            draw.depth_test = boss;
            draw.depth_write = boss;
        }
    }
}

// decomp2: sh_effect_hit_draw: the burst's frames by frames left, over everything
static void draw_hit(const ShotView& view, const ShotFx& fx, float frame, const Mtx& to_world, Scene& scene) {
    static constexpr int bursts[17] = {13, 13, 13, 12, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0};
    static constexpr int glows[17] = {5, 5, 5, 5, 5, 5, 5, 4, 4, 3, 3, 2, 2, 1, 1, 0, 0};
    static constexpr float sizes[17] = {1.3f, 1.25f, 1.2f, 1.15f, 1.1f, 1.05f, 1.0f, 0.95f, 0.9f,
                                        0.85f, 0.8f, 0.75f, 0.7f, 0.65f, 0.6f, 0.55f, 0.5f};
    static constexpr float alphas[17] = {0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f, 0.7f, 0.7f, 0.7f,
                                         0.7f, 0.7f, 0.7f, 0.7f, 0.7f, 0.7f, 0.7f, 0.7f};
    const ShotFxModels& models = shot_fx_models[view.course];
    const int t = std::clamp(fx.timer, 0, 16);
    const float depth = std::fabs(transform_point(scene.camera, fx.pos).z);
    float size = depth > 150 ? 3.0f : depth / 50;
    size *= (3.0f + 3.0f * static_cast<float>(32 - t) / 32) * sizes[t] * (fx.big ? 0.7f : 0.2f);
    Mtx m = shot_fx_facing(scene, fx.pos, to_world);
    rotate_z(m, fx.spin);
    scale(m, {size, size, size});
    translate(m, {0, 0, 1});
    rotate_z(m, fx.spin);
    rotate_y(m, static_cast<int>(4096 * std::sin(frame * 4096 * 3.14159265f / 32768)));
    rotate_x(m, static_cast<int>(4096 * std::sin((frame * 4096 + 16384) * 3.14159265f / 32768)));
    const int glow = models.hit_glow + glows[t], burst = models.hit + bursts[t];
    if (glow < view.model_count) {
        add_shot_fx(scene, view.first + glow, m, 0.7f * alphas[t], {1, 1, 1, 1}, true);
    }
    if (burst < view.model_count) {
        add_shot_fx(scene, view.first + burst, m, 1, {1, 1, 1, 1}, true);
    }
}

// decomp2: sh_effect_ray_draw: a triangle from the boss, flickering, added
static void draw_ray(const ShotFx& fx, Scene& scene) {
    Quad& quad = scene.quads.emplace_back();
    quad.corners[0] = quad.corners[3] = transform_point(scene.camera, fx.pos);
    quad.corners[1] = transform_point(scene.camera, fx.trail[0]);
    quad.corners[2] = transform_point(scene.camera, fx.trail[1]);
    quad.colour = {1, 1, 208.0f / 255, (fx.timer & 1 ? 160.0f : 128.0f) / 255};
    quad.blend = SpriteBlend::add;
}

void draw_shot_effects(const ShotView& view, const World& world, float part, Scene& scene) {
    if (view.first < 0 || view.course < 0 || view.course > 2) {
        return;
    }
    const ShotFxModels& models = shot_fx_models[view.course];
    const Mtx to_world = inverse(scene.camera);
    const float frame = static_cast<float>(world.tick) + part;
    for (const ShotFx& fx : view.fx) {
        switch (fx.kind) {
        case ShotFxKind::hit:
            draw_hit(view, fx, frame, to_world, scene);
            break;
        case ShotFxKind::puff: {
            // decomp2: sh_effect_puff_draw: a dark one and a light one turned an eighth, growing and fading
            if (models.puff >= view.model_count) {
                break;
            }
            const float t = static_cast<float>(fx.timer) - part;
            const float size = 2.5f * (1 + (puff_steps - t) / puff_steps);
            const float alpha = std::clamp(t / puff_steps, 0.0f, 1.0f);
            Mtx m = shot_fx_facing(scene, fx.pos, to_world);
            scale(m, {size, size, size});
            add_shot_fx(scene, view.first + models.puff, m, alpha, {0, 0, 0, 1}, false);
            rotate_z(m, 0x2000);
            add_shot_fx(scene, view.first + models.puff, m, alpha, {1, 1, 1, 1}, false);
            break;
        }
        case ShotFxKind::spark:
        case ShotFxKind::boss_spark:
            draw_spark(view, fx, to_world, scene);
            break;
        case ShotFxKind::ray:
            draw_ray(fx, scene);
            break;
        case ShotFxKind::gather:
        case ShotFxKind::shock: {
            // decomp2: sh_effect_gather_draw (a ring closing in), sh_effect_shock_draw (one spreading, nearly edge-on)
            if (models.ring >= view.model_count) {
                break;
            }
            const float t = (static_cast<float>(fx.timer) - part) / shot_fps;
            Mtx m = shot_fx_facing(scene, fx.pos, to_world);
            if (fx.kind == ShotFxKind::shock) {
                rotate_z(m, 0x800);
                rotate_x(m, 0x3A00);
            }
            const float size = fx.kind == ShotFxKind::gather ? 500 * t : 1000 * (1 - t);
            scale(m, {size, size, size});
            add_shot_fx(scene, view.first + models.ring, m, fx.kind == ShotFxKind::gather ? 1 - t : t, {1, 1, 1, 1},
                        false);
            break;
        }
        default:
            break;
        }
    }
}
