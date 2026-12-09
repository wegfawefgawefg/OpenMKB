// Game 1's ending after Expert as it is seen: the house (its stone gate and its door), the bananas
// piled in it shaking, then tumbling out over the island, and the bananas the monkeys hold.
// decomp: ending.c ending_hgate_draw, set_house_ending_bananas, free_house_ending_bananas,
// time_house_ending_banana_falls, ending_banana_main's kinds 1-3, ending_banana_each_coli,
// ending_banana_draw, ending_chara_draw (chara->model)
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/ending_view.hpp"
#include "view/stage_view.hpp"

#include <algorithm>
#include <cmath>

static constexpr int house_moves = 1;    // unk8 & 1 clear: it moves
static constexpr int house_damped = 2;   // unk8 & 2 clear: it slows
static constexpr int house_fades = 4;    // close to the camera
static constexpr int house_bumps = 8;    // into the others
static constexpr int house_floor = 0x10; // stops on the ground
static constexpr int house_pushed = 0x20; // off the house, the gate and GonGon

static float house_rand(EndingView& view) {
    view.seed = view.seed * 0x41C64E6Du + 0x3039u;
    return static_cast<float>((view.seed >> 16) & 0x7FFF) / 32767.0f;
}

static float radius_of(const StageView& stage, const EndingHouseBanana& banana) {
    const PlaceModel model = find_model(stage, banana.seal ? "SEAL_BANANA" : "HOUSE_BANANA");
    return model.id >= 0 ? model.radius : 0.25f;
}

// decomp: set_house_ending_bananas
static void set_house_bananas(EndingView& view, const Stage& stage) {
    view.house.clear();
    for (const HouseBanana& from : stage.house_bananas) {
        EndingHouseBanana& banana = view.house.emplace_back();
        banana.kind = 1;
        banana.flags = house_moves | house_damped;
        banana.seal = from.seal;
        banana.pos = banana.last = banana.home = from.pos;
        Mtx turn = identity();
        rotate_z(turn, from.turn.z);
        rotate_y(turn, from.turn.y);
        rotate_x(turn, from.turn.x);
        const Angles angles = to_angles(turn);
        banana.turn = banana.last_turn = {static_cast<float>(angles.x), static_cast<float>(angles.y),
                                          static_cast<float>(angles.z)};
        banana.size = from.size;
    }
}

// decomp: free_house_ending_bananas
static void free_house_bananas(EndingView& view) {
    for (EndingHouseBanana& banana : view.house) {
        if (banana.kind == 1) {
            banana.kind = 2;
            banana.timer = 0;
            banana.flags = (banana.flags & ~house_moves) | house_damped;
        }
    }
}

// decomp: time_house_ending_banana_falls: the ones furthest down a random way go first
static void time_house_falls(EndingView& view) {
    Mtx turn = identity();
    rotate_y(turn, static_cast<int>(house_rand(view) * 1023.0f) - 0x200);
    rotate_z(turn, static_cast<int>(house_rand(view) * 32767.0f) - 0x4000);
    const Vec3 way = transform_vector(turn, {0, -1, 0});
    for (EndingHouseBanana& banana : view.house) {
        if (banana.kind == 2 && banana.timer <= 0) {
            const float along = 1.0f + dot_normalized(banana.pos, way);
            banana.timer = static_cast<int>(1.0f + 60.0f * along * (0.9f + 0.2f * house_rand(view)));
        }
    }
}

// decomp: ending_banana_each_coli
static void bump_bananas(EndingView& view, const StageView& stage) {
    for (std::size_t a = 0; a < view.house.size(); ++a) {
        EndingHouseBanana& one = view.house[a];
        if ((one.flags & house_bumps) == 0) {
            continue;
        }
        const float r1 = 0.5f * radius_of(stage, one) * one.size.x;
        Vec3 p1 = one.pos;
        for (std::size_t b = a + 1; b < view.house.size(); ++b) {
            EndingHouseBanana& two = view.house[b];
            if ((two.flags & house_bumps) == 0) {
                continue;
            }
            const float r2 = 0.5f * radius_of(stage, two) * two.size.x;
            const float reach = r1 + r2;
            Vec3 p2 = two.pos;
            Vec3 d = p1 - p2;
            if (std::fabs(d.x) > reach || std::fabs(d.z) > reach || std::fabs(d.y) > reach || distance(p1, p2) >= reach) {
                continue;
            }
            const Vec3 mid = p2 + d * (r2 / reach);
            normalize(d);
            Vec3 push = mid + d * r1 - p1;
            p1 = p1 + push * 0.5f;
            one.vel = one.vel + push * (0.25f / r1);
            push = mid - d * r2 - p2;
            p2 = p2 + push * 0.5f;
            two.vel = two.vel + push * (0.25f / r2);
            two.pos = p2;
        }
        one.pos = p1;
    }
}

// out of a ball round `centre`, if it is in it: by what it is in (`by_depth`), or by the ball's size
static void push_out(EndingHouseBanana& banana, Vec3 centre, float reach, float give, bool by_depth) {
    const Vec3 d = banana.pos - centre;
    if (dot(d, d) >= reach * reach) {
        return;
    }
    const Vec3 push = by_depth ? with_length(banana.pos, reach) - banana.pos : with_length(d, reach);
    banana.pos = banana.pos + push * give;
    banana.vel = banana.vel + push * 0.01f;
}

static void step_one(EndingView& view, int index, const World& world, const StageView& stage) {
    EndingHouseBanana& banana = view.house[static_cast<std::size_t>(index)];
    const Ending& ending = world.ending;
    const float radius = radius_of(stage, banana);
    const int number = 512 - index; // the original's countdown over its list
    if (banana.kind == 2) {
        const float y = banana.pos.y;
        Mtx turn = identity();
        rotate_y(turn, static_cast<int>((world.tick << 10) + static_cast<std::uint32_t>(number)));
        const Vec3 side = transform_vector(turn, {0.25f * y * ending.seconds, 0, 0});
        Mtx sway = translation(side);
        const float lean = 1024.0f * y * ending.seconds;
        rotate_x(sway, static_cast<int>(lean * sine(static_cast<int>((world.tick << 11) + static_cast<std::uint32_t>(number)))));
        rotate_z(sway, static_cast<int>(lean * sine(static_cast<int>((world.tick << 11) + static_cast<std::uint32_t>(number) + 0x4000))));
        Vec3 to = transform_point(sway, banana.home);
        to.y = std::max(to.y, banana.home.y);
        banana.vel = {0.1f * (to.x - banana.pos.x), 0.1f * (to.y - banana.pos.y), 0.05f * (to.z - banana.pos.z)};
        banana.spin = {0, 0, 0};
        if (banana.timer != 0) {
            banana.timer -= 1;
            if (banana.timer == 0) {
                banana.kind = 3;
                banana.flags = (banana.flags & ~(house_moves | house_damped)) | house_fades | house_floor | house_pushed;
                if (number & 1) {
                    banana.flags |= house_bumps;
                }
                const Vec3 out = with_length(banana.pos, 0.001f + 0.05f * house_rand(view));
                banana.vel = banana.vel + Vec3{out.x, 0.05f + 4.0f * out.y, out.z};
                banana.spin = banana.spin + Vec3{2048.0f * (house_rand(view) - 0.5f),
                                                 2048.0f * (house_rand(view) - 0.5f),
                                                 2048.0f * (house_rand(view) - 0.5f)};
            }
        }
    }
    if ((banana.flags & house_damped) == 0) {
        banana.vel = banana.vel * 0.99f;
        banana.spin = banana.spin * 0.984375f;
    }
    if ((banana.flags & house_moves) == 0) {
        banana.vel.y += -0.008f;
        banana.pos = banana.pos + banana.vel;
        banana.turn = banana.turn + banana.spin;
    }
    if (banana.flags & house_pushed) {
        const float size = radius * banana.size.x;
        push_out(banana, {0, 0, 0}, 2.0f + size, 0.025f, true);
        push_out(banana, {0, 1, 3}, 1.5f + size, 0.05f, false);
        push_out(banana, ending.actors[3].pos, 1.0f + size, 0.05f, false);
    }
    if (banana.flags & house_floor) {
        Mtx turn = identity();
        rotate_y(turn, static_cast<int>(banana.turn.y));
        rotate_x(turn, static_cast<int>(banana.turn.x));
        rotate_z(turn, static_cast<int>(banana.turn.z));
        const Vec3 tip = transform_vector(turn, {0.70710677f, 0.70710677f, 0});
        const float rest = radius * banana.size.x * (0.3f + 0.7f * std::fabs(tip.y));
        if (banana.pos.y < -0.4f + rest) {
            banana.pos.y = -0.4f + rest;
            float into = banana.vel.y;
            if (into < 0) {
                banana.spin = banana.spin * 0.96875f;
                const Vec3 up = inverse_vector(turn, {0, 1, 0});
                const int roll = ((number * 0x800) & 0x1FFF) - 0xFFF + arc_tangent(-up.z, up.y);
                banana.spin.x += (256.0f + 256.0f * std::fabs(into)) * cosine(static_cast<std::int16_t>(roll));
                if (into < -0.1f) {
                    const float kick = 16384.0f * (0.1f + into);
                    banana.spin.x += kick * (house_rand(view) - 0.5f);
                    banana.spin.y += kick * (house_rand(view) - 0.5f);
                    banana.spin.z += kick * (house_rand(view) - 0.5f);
                }
                Vec3 vel = banana.vel;
                into = -into;
                vel.y += into;
                vel = vel * 0.9f;
                vel.y += into * 0.6f;
                banana.vel = vel;
            }
        }
    }
}

void step_house_view(EndingView& view, const World& world, const Stage* stage, const StageView& stage_view) {
    const Ending& ending = world.ending;
    const int state = static_cast<int>(ending.state);
    if (state == 20 && stage != nullptr && view.house_state != 20) {
        view.bananas = {}; // ending_banana_init
        set_house_bananas(view, *stage);
    }
    if (state == 26 && view.house_state != 26) {
        free_house_bananas(view);
    }
    if (state == 26 && ending.timer == 389) {
        time_house_falls(view);
    }
    view.house_state = state;
    bump_bananas(view, stage_view);
    for (std::size_t i = 0; i < view.house.size(); ++i) {
        EndingHouseBanana& banana = view.house[i];
        banana.last = banana.pos;
        banana.last_turn = banana.turn;
        step_one(view, static_cast<int>(i), world, stage_view);
    }
}

static Mtx gate_wall(const EndingGate& gate) {
    Mtx m = translation(gate.wall + gate.shake);
    rotate_y(m, gate.turn[1]);
    rotate_x(m, gate.turn[0]);
    rotate_z(m, gate.turn[2]);
    return m;
}

static Mtx lerp_mtx(const Mtx& a, const Mtx& b, float t) {
    Mtx out;
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 4; ++c) {
            out.m[r][c] = a.m[r][c] + (b.m[r][c] - a.m[r][c]) * t;
        }
    }
    return out;
}

// decomp: ending_chara_draw's chara->model: the banana in a monkey's hand
struct HeldBanana {
    const char* model;
    int joint;
    Vec3 at;
    int x, y, z;
};
static constexpr HeldBanana held_bananas[3] = {{"", 0, {0, 0, 0}, 0, 0, 0},
                                               {"AIAI_BNN", 10, {0.05f, 0.13f, 0.12f}, -0x58E3, -0x1555, 0x438E},
                                               {"GAL_BNN", 15, {0.05f, 0.0f, -0.094f}, 0x20B7, -0x6BE1, -0x26E9}};

void draw_house_view(const EndingView& view, const Mtx& camera, const StageView& stage, const World& last,
                     const World& world, float alpha, Scene& scene) {
    const Ending& ending = world.ending;
    // the house. decomp: ending_hgate_draw
    if (ending.gate.state != 0) {
        const PlaceModel gate = find_model(stage, "STONE_GATE"), wall = find_model(stage, "WALL_PARTS");
        if (gate.id >= 0) {
            ModelDraw draw;
            draw.model = gate.id;
            draw.transform = translation(last.ending.gate.pos + (ending.gate.pos - last.ending.gate.pos) * alpha);
            scene.models.push_back(draw);
        }
        if (wall.id >= 0) {
            ModelDraw draw;
            draw.model = wall.id;
            const bool fresh = last.ending.gate.state == 0;
            draw.transform = lerp_mtx(gate_wall(fresh ? ending.gate : last.ending.gate), gate_wall(ending.gate), alpha);
            scene.models.push_back(draw);
        }
    }
    for (int i = 0; i < 4; ++i) {
        const EndingActor& actor = ending.actors[i];
        const MonkeyView& monkey = view.monkeys[static_cast<std::size_t>(i)];
        if (actor.monkey > 3 || !monkey.used || actor.held == ending_held_none || actor.held > ending_held_meemee ||
            (actor.flags & ending_actor_hidden)) {
            continue;
        }
        const HeldBanana& held = held_bananas[actor.held];
        const PlaceModel model = find_model(stage, held.model);
        if (model.id < 0) {
            continue;
        }
        ModelDraw draw;
        draw.model = model.id;
        Mtx m = ending_joint(view, actor, i, held.joint);
        translate(m, held.at);
        rotate_z(m, held.z);
        rotate_y(m, held.y);
        rotate_x(m, held.x);
        draw.transform = m;
        scene.models.push_back(draw);
    }
    // the pile inside (u_ending_draw, endingInfo.flags & 1)
    if (ending.flags & ending_flag_house) {
        const PlaceModel inside = find_model(stage, "INSIDE_BANANA");
        if (inside.id >= 0) {
            ModelDraw draw;
            draw.model = inside.id;
            draw.transform = identity();
            scene.models.push_back(draw);
        }
    }
    // the bananas in the house. decomp: ending_banana_draw
    const PlaceModel house = find_model(stage, "HOUSE_BANANA"), seal = find_model(stage, "SEAL_BANANA");
    for (const EndingHouseBanana& banana : view.house) {
        const PlaceModel& model = banana.seal ? seal : house;
        if (banana.kind == 0 || model.id < 0) {
            continue;
        }
        const Vec3 pos = banana.last + (banana.pos - banana.last) * alpha;
        const Vec3 turn = banana.last_turn + (banana.turn - banana.last_turn) * alpha;
        float opacity = 1;
        if (banana.flags & house_fades) {
            const float scale = std::max({banana.size.x, banana.size.y, banana.size.z});
            const float before = -(model.radius * scale) - transform_point(camera, pos).z;
            if (before < 0) {
                continue;
            }
            opacity = std::min(opacity, before);
        }
        ModelDraw draw;
        draw.model = model.id;
        Mtx m = translation(pos);
        rotate_y(m, static_cast<int>(turn.y));
        rotate_x(m, static_cast<int>(turn.x));
        rotate_z(m, static_cast<int>(turn.z));
        scale(m, banana.size);
        draw.transform = m;
        draw.colour.a = opacity;
        draw.sort = opacity < 1 ? Sort::all : Sort::translucent;
        scene.models.push_back(draw);
    }
}
