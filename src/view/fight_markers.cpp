// 1P over each ball and a crown over the leaders, drawn just in front of the camera so nothing hides
// them. One whose ball is off the screen waits at the edge, turned to point at it. The players at
// this machine get the bigger markers, in front; anyone else's that would cover one is stacked
// above it. decomp: fight_draw_markers, fight_markers_update
#include "view/fight_view.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/draw.hpp"

#include <algorithm>
#include <cmath>

static constexpr int crown = 78; // in m_fight.gma; game 2's is FightView::crown2
static constexpr float edge = 0.8f; // of the half sizes, the furthest out a marker goes
static constexpr float low_edge = 0.6f; // and down: above the panels
static constexpr float ours = 0.12f; // sizes, of the view's half height
static constexpr float theirs = 0.085f;
static constexpr int words_step = 60; // of the round's end, when the winners' words come

struct Marker {
    int player;
    float x, y;  // at a distance of 1
    float size;  // of the model
    float tilt;  // radians, 0 pointing down
    float alpha;
    bool local;
    bool crowned;
    bool computer; // its arrow says COM
};

// 0 to 1: how much of a fighter's marker shows
static float marker_alpha(const World& world, int i, float part) {
    const Fight& fight = world.fight;
    const Fighter& fighter = fight.fighters[i];
    if (!fighter.in || world.balls[i].state == BallState::waiting) {
        return 0;
    }
    if (fighter.state != FighterState::play && fighter.state != FighterState::hover) {
        return 0;
    }
    switch (fight.phase) {
    case FightPhase::intro:
    case FightPhase::results:
        return 0;
    case FightPhase::round_end: {
        // the winners' until their words come
        if (fighter.rank != 0) {
            return 0;
        }
        const float since = static_cast<float>(fight.steps) + part - words_step;
        return std::clamp(1 - since / 12, 0.0f, 1.0f);
    }
    default:
        return 1;
    }
}

// the arrows are about 1.3 wide (COM 1.8) and 1.25 tall, their tip at 0
static float width_of(const Marker& m) {
    return m.size * (m.computer ? 1.8f : 1.35f);
}

static float height_of(const Marker& m) {
    return m.size * (m.crowned ? 2.4f : 1.3f);
}

// b above a, if they would cover each other
static bool overlaps(const Marker& a, const Marker& b) {
    return std::fabs(a.x - b.x) < 0.5f * (width_of(a) + width_of(b)) && b.y < a.y + height_of(a) &&
           a.y < b.y + height_of(b);
}

void draw_fight_markers(const FightView& view, const World& last, const World& world, std::span<const int> locals,
                        float part, float aspect, Scene& scene) {
    const Fight& fight = world.fight;
    const float ty = std::tan(scene.fov_y * 3.14159265f / 360), tx = ty * aspect;
    Marker markers[max_players];
    int count = 0;
    // ours first, so they keep their places
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < max_players; ++i) {
            const bool local = std::find(locals.begin(), locals.end(), i) != locals.end();
            if (local != (pass == 0)) {
                continue;
            }
            const float alpha = marker_alpha(world, i, part);
            if (alpha <= 0 || view.arrows[4] < 0) {
                continue;
            }
            const Vec3 ball = last.balls[i].pos + (world.balls[i].pos - last.balls[i].pos) * part;
            const Vec3 v = transform_point(scene.camera, ball + Vec3{0, ball_radius + 0.25f, 0});
            if (v.z > -0.5f) {
                continue;
            }
            const bool computer = fight.fighters[i].computer || i >= 4;
            Marker m = {i, v.x / -v.z, v.y / -v.z, (local ? ours : theirs) * ty, 0, alpha, local, false, computer};
            // held inside the edge, pointing out at the ball
            const float out = std::max({std::fabs(m.x / tx), m.y / ty, -m.y / ty * edge / low_edge});
            const bool off = out > edge;
            if (off) {
                m.x *= edge / out;
                m.y *= edge / out;
                m.tilt = std::atan2(m.x, -m.y);
                m.size *= 0.75f;
                m.alpha *= 0.7f;
            }
            m.crowned = fight.fighters[i].rank == 0 && fight.leaders < fighter_count(world) &&
                        fight.phase != FightPhase::intro;
            if (!local) {
                for (int tries = 0; tries < max_players; ++tries) {
                    bool moved = false;
                    for (int k = 0; k < count; ++k) {
                        if (!overlaps(markers[k], m)) {
                            continue;
                        }
                        // along the edge, or stacked above
                        if (off) {
                            const float side = m.x < markers[k].x ? -1.0f : 1.0f;
                            m.x = markers[k].x + side * 0.5f * (width_of(markers[k]) + width_of(m));
                        } else {
                            m.y = markers[k].y + height_of(markers[k]);
                        }
                        moved = true;
                    }
                    if (!moved) {
                        break;
                    }
                }
            }
            markers[count++] = m;
        }
    }
    const Mtx to_world = inverse(scene.camera);
    for (int k = 0; k < count; ++k) {
        const Marker& m = markers[k];
        const Fighter& fighter = fight.fighters[m.player];
        const int arrow = m.computer ? 4 : m.player;
        const ModelId model = view.arrows[arrow] >= 0 ? view.arrows[arrow] : view.arrows[4];
        const float depth = m.local ? 0.95f : 1.0f; // ours in front
        // the arrow's tip is at the ball
        Mtx place = translation({m.x * depth, m.y * depth, -depth});
        rotate_z(place, static_cast<int>(m.tilt * 10430.378f));
        Mtx shown = place;
        scale(shown, {m.size * depth, m.size * depth, m.size * depth});
        ModelDraw& draw = add_model(scene, model, multiply(to_world, shown), Sort::all);
        draw.colour.a = m.alpha;
        draw.fog = false;
        if (fighter.invincible > 0 && !(fighter.invincible & 8)) {
            const Colour tint = fight_colour(world.players[m.player].ball_colour);
            draw.add = {0.5f * tint.r, 0.5f * tint.g, 0.5f * tint.b, 0};
        } else if (arrow == 4) {
            const Colour tint = fight_colour(world.players[m.player].ball_colour);
            draw.colour = {tint.r, tint.g, tint.b, m.alpha};
        }
        const ModelId crown_model = fight.game == Game::two ? view.crown2 : view.first < 0 ? -1 : view.first + crown;
        if (!m.crowned || crown_model < 0) {
            continue;
        }
        // smaller the more share the lead
        const float crown_size = m.size * depth * 0.8f *
                                 (1 - static_cast<float>(fight.leaders - 1) / static_cast<float>(fighter_count(world)));
        Mtx above = place;
        translate(above, {0, 1.3f * m.size * depth, 0});
        rotate_z(above, static_cast<int>(std::sin(static_cast<float>(world.tick) * 0.05f) * 1500));
        scale(above, {crown_size, crown_size, crown_size});
        translate(above, {0, -0.634f, 0}); // the model's middle is above its foot
        ModelDraw& gold = add_model(scene, crown_model, multiply(to_world, above), Sort::all);
        gold.colour = {1, 0.9f, 0.5f, m.alpha};
        gold.fog = false;
    }
}

// a ring round each ball, turning, its colour pulsing to white, on the ball's near side.
// decomp: fight_draw_rings
void draw_fight_rings(const FightView& view, const World& last, const World& world, float part, Scene& scene) {
    if (view.ring < 0 || world.fight.phase == FightPhase::intro || world.fight.phase == FightPhase::results) {
        return;
    }
    const Mtx to_world = inverse(scene.camera);
    const float t = static_cast<float>(world.tick) + part;
    for (int i = 0; i < max_players; ++i) {
        const Fighter& fighter = world.fight.fighters[i];
        if (!fighter.in || world.balls[i].state == BallState::waiting ||
            (fighter.state != FighterState::play && fighter.state != FighterState::hover)) {
            continue;
        }
        const Vec3 ball = last.balls[i].pos + (world.balls[i].pos - last.balls[i].pos) * part;
        const Vec3 v = transform_point(scene.camera, ball);
        if (v.z >= -ball_radius) {
            continue;
        }
        const float f = (v.z + ball_radius) / v.z;
        Mtx place = translation(v * f);
        scale(place, {f, f, f});
        rotate_z(place, static_cast<int>(t * 128));
        const float a = 0.5f * (1 + std::sin((t * 2048 + static_cast<float>(i) * 4096) * 6.2831853f / 65536));
        const Colour c = fight_colour(world.players[i].ball_colour);
        ModelDraw& draw = add_model(scene, view.ring, multiply(to_world, place), Sort::all);
        draw.colour = {a + (1 - a) * c.r, a + (1 - a) * c.g, a + (1 - a) * c.b, 0.75f};
        draw.depth_write = false;
    }
}
