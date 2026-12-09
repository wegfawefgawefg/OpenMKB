// Monkey Shot's effects kept at a place on the screen: the score pop-ups, the ring out of a sight as
// it fires and the flash where a wave comes from. decomp2: shooting_effect.c
#include "view/shot_effects.hpp"

#include "math/mtx.hpp"
#include "view/draw.hpp"

#include <algorithm>
#include <cmath>

static constexpr float sight_depth = 0.22f; // decomp2: SIGHT_Z
static constexpr float sight_drawn = 22.0f; // ours: drawn this far, bigger to match, past the near plane

static float sine(float angle) {
    return std::sin(angle * 3.14159265f / 32768);
}

// a place on the 640x480 screen (from its middle, y up) at `depth`, in the world
static Mtx on_screen(float x, float y, float depth, const Mtx& to_world) {
    const float s = depth / shot_focal;
    return multiply(to_world, translation({x * s, y * s, -depth}));
}

// decomp2: the players' colours of sh_effect_score_draw
static Colour score_colour(int player) {
    static constexpr Colour colours[4] = {{1, 0.3f, 0.3f, 1}, {0.475f, 0.698f, 1, 1}, {1, 1, 0.475f, 1},
                                          {0.475f, 1, 0.742f, 1}};
    return colours[player & 3];
}

// decomp2: sh_digit: place 1 is the last
static int digit(int n, int place) {
    for (int i = 1; i < place; ++i) {
        n /= 10;
    }
    return n % 10;
}

// decomp2: sh_effect_score_draw, sh_effect_score2_draw: it rises out of a line, jumps up turning,
// wobbles, then spins and shrinks flying to its player's score
static void draw_score(const ShotView& view, const ShotFx& fx, float part, const Mtx& to_world, Scene& scene) {
    const ShotFxModels& models = shot_fx_models[view.course];
    const int score = std::min(fx.points, 99999);
    const int count = score >= 10000 ? 5 : score >= 1000 ? 4 : score >= 100 ? 3 : score >= 10 ? 2 : 1;
    const float t1 = shot_fps, t2 = 2.3f * shot_fps, t3 = shot_fps * 3 - 10, t4 = 10;
    const float timer = static_cast<float>(fx.timer) - part;
    const float depth = -fx.vel.z;
    const Mtx at = on_screen(fx.vel.x, fx.vel.y, depth, to_world);
    const float near = depth / 50;
    for (int i = 0; i <= count; ++i) {
        const bool mark = i == count;
        if (mark && !fx.big) {
            break;
        }
        const int model = mark ? models.times2 : models.digits + digit(score, i + 1);
        if (model >= view.model_count) {
            continue;
        }
        // DIGIT_X, MARK_X
        const float x = mark ? 0.8f * (0.5f + static_cast<float>(count) / 2 - 0.5f)
                             : 0.8f * (static_cast<float>(count) / 2 - static_cast<float>(i) - 0.5f);
        const float y = mark ? -0.5f : 0;
        Mtx m = at;
        float alpha = 1;
        if (timer < t1) {
            scale(m, {timer / t1 * near * 4, timer / t1 * near * 4, timer / t1 * near});
            rotate_z(m, static_cast<int>(t1 - timer) << 12);
            translate(m, {x, y, 0});
        } else if (timer < t2) {
            const float k = (t2 - timer) / (t2 - t1);
            const float wobble = 0.2f * sine(262144 * k) * sine(16384 + 16384 * k);
            scale(m, {near * 4 * (1 - wobble), near * 4 * (1 + wobble), near});
            translate(m, {x, y, 0});
            rotate_y(m, static_cast<int>(4096 * sine(static_cast<float>(static_cast<int>(t2 - timer) << 10))));
        } else if (timer < t3) {
            const float jump_time = (t3 - timer) / (t3 - t2);
            scale(m, {near * 4 * 0.9f, near * 4 * 1.2f, near});
            translate(m, {x, y + sine(32768 * jump_time), 0});
            rotate_y(m, static_cast<int>(t3 - timer) << 12);
            alpha = 0.3f + 0.7f * jump_time;
            scale(m, {alpha, alpha, alpha});
        } else {
            const float rise = (shot_fps * 3 - timer) / t4;
            scale(m, {near * 4, near * 4 * rise, near});
            translate(m, {x, y, 0});
            alpha = 0.3f * rise;
        }
        if (mark) {
            scale(m, {0.6f, 0.6f, 0.6f});
        }
        add_shot_fx(scene, view.first + model, m, alpha, mark ? Colour{1, 0.55f, 0, 1} : score_colour(fx.player),
                    true);
    }
}

// decomp2: sh_effect_sight_draw: a ring that spreads round a player's sight
static void draw_sight_ring(const ShotView& view, const World& world, const ShotFx& fx, float part,
                            const Mtx& to_world, Scene& scene) {
    static constexpr Colour colours[4] = {{1, 0, 0, 1}, {0.275f, 0.498f, 1, 1}, {0.986f, 1, 0.175f, 1},
                                          {0.175f, 1, 0.342f, 1}};
    const int model = shot_fx_models[view.course].ring;
    if (model >= view.model_count || fx.player < 0 || fx.player >= max_players) {
        return;
    }
    float t = (shot_fps / 4.0f - (static_cast<float>(fx.timer) - part)) / (shot_fps / 4.0f);
    t = std::clamp(t * t, 0.0f, 1.0f);
    Mtx m = on_screen(fx.vel.x, fx.vel.y, sight_drawn, to_world);
    const float size = sight_drawn / sight_depth * 0.025f *
                       world.shot.gunners[static_cast<std::size_t>(fx.player)].sight_size * (1 + 2 * t);
    scale(m, {size, size, size});
    add_shot_fx(scene, view.first + model, m, 1 - t, colours[fx.player & 3], true);
}

// decomp2: sh_effect_wave_draw: where the next wave comes from, a turning flash that grows and goes
static void draw_wave(const ShotView& view, const World& world, const ShotFx& fx, float part, const Mtx& to_world,
                      Scene& scene) {
    const int model = shot_fx_models[view.course].wave;
    if (model >= view.model_count) {
        return;
    }
    const float timer = static_cast<float>(fx.timer) - part;
    const float half = shot_fps / 2.0f;
    const float grow = timer < half ? timer / half : (shot_fps - timer) / half;
    Mtx m = on_screen(fx.vel.x, fx.vel.y, 70, to_world);
    scale(m, {45 * grow, 45 * grow, 45 * grow});
    rotate_z(m, static_cast<int>(world.tick << 10));
    add_shot_fx(scene, view.first + model, m, 1, {1, 1, 1, 1}, false);
}

void draw_shot_screen_effects(const ShotView& view, const World& world, float part, Scene& scene) {
    if (view.first < 0 || view.course < 0 || view.course > 2) {
        return;
    }
    // the screen's place, without the camera's turn
    Mtx to_world = inverse(scene.camera);
    for (const ShotFx& fx : view.fx) {
        switch (fx.kind) {
        case ShotFxKind::wave:
            draw_wave(view, world, fx, part, to_world, scene);
            break;
        case ShotFxKind::sight:
            draw_sight_ring(view, world, fx, part, to_world, scene);
            break;
        default:
            break;
        }
    }
    // decomp2: sh_effects_draw_scores: the scores, over everything else
    for (const ShotFx& fx : view.fx) {
        if (fx.kind == ShotFxKind::score || fx.kind == ShotFxKind::score2) {
            draw_score(view, fx, part, to_world, scene);
        }
    }
}

// in the results and while the stop watch holds, the stage and background as drawn are copied and
// drawn back over them; what comes after is drawn over that. decomp2: sh_draw_scene
bool shot_screen_copied(const MonkeyShot& shot) {
    return shot.stop_steps > 0 || shot.phase == ShotPhase::result || shot.phase == ShotPhase::result2;
}

// the copy in grey (GX_TF_I8), times 0xFFFEF8 at 0xCC over the view, the right way round.
// decomp2: sh_draw_screen_copy (half the screen's size there)
void add_shot_screen_copy(Scene& scene) {
    Quad& quad = scene.quads.emplace_back();
    quad.texture = screen_whole;
    quad.whole_view = true;
    quad.depth_test = false;
    quad.grey = true;
    quad.blend = SpriteBlend::alpha;
    quad.colour = {1, 0xFE / 255.0f, 0xF8 / 255.0f, 0xCC / 255.0f};
    static constexpr float corners[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (int i = 0; i < 4; ++i) {
        quad.uv[i][0] = scene.rect[0] + corners[i][0] * scene.rect[2];
        quad.uv[i][1] = scene.rect[1] + corners[i][1] * scene.rect[3];
    }
}
