// Monkey Boat: item boxes floating down the course, and what is fired from them. decomp2: boat_item.c,
// boat_ball.c's item queue (fn_14_8E70, fn_14_9064, fn_14_A588, fn_14_9F18)
#include "math/trig.hpp"
#include "stage/stage.hpp"
#include "math/mtx.hpp"
#include "world/boat.hpp"
#include "world/collide.hpp"
#include "world/step.hpp"
#include "world/world.hpp"

#include <algorithm>

static constexpr float torpedo_speed = 0.45f; // TORPEDO SPD
static constexpr float boat_size_full = 0.75f; // the boat's own scale, against which 0.86 is its radius
static constexpr int box_every = 3 * 60;
static constexpr int box_life = 10 * 60;
static constexpr int fired_life = 60;
static constexpr int item_gap = 10; // 10/60 s between uses
static constexpr float item_gravity = 3.6f * (9.8f / (60.0f * 60.0f));
static constexpr float item_air_drag = 0.995f, item_water_drag = 0.985f; // AIR RESIST, WATER RESIST
static constexpr float whirl_radius = 5.5f, whirl_depth = -3.0f;      // VORTEX DIST, the dip
static constexpr float whirl_pow = 0.004f;                             // VORTEX POW
static constexpr int whirl_rot = -0x3800;                              // VORTEX ROT
// decomp2: fn_14_159CC: which place a box goes in front of
static constexpr std::uint8_t box_places[] = {3, 2, 1, 0, 3, 2, 1, 3, 2, 3, 3};
static constexpr BoatItem plain_items[] = {BoatItem::torpedo, BoatItem::vortex, BoatItem::whale};
static constexpr BoatItem catch_up_items[] = {BoatItem::torpedo, BoatItem::power, BoatItem::vortex,
                                              BoatItem::power, BoatItem::whale, BoatItem::power};

static BoatThing* free_thing(BoatRace& race) {
    for (BoatThing& thing : race.things) {
        if (thing.kind == BoatThingKind::none) {
            return &thing;
        }
    }
    return nullptr;
}

static float random_unit(World& world) {
    return static_cast<float>(boat_random(world)) / 32767.0f;
}

static float course_wrap(const BoatRace& race, float t) {
    return race.course == 2 ? std::min(t, 100.0f) : wrap_course(t);
}

// decomp2: fn_14_159CC: every 3 s an item box on the course 13 ahead of a boat
static void spawn_item_box(World& world, const Stage& stage) {
    BoatRace& race = world.boat;
    const int place = box_places[boat_random(world) % static_cast<int>(sizeof(box_places))];
    if (place >= race.boats) {
        return;
    }
    const int ahead_of = race.by_place[static_cast<std::size_t>(place)];
    const Boater& b = race.boaters[static_cast<std::size_t>(ahead_of)];
    BoatThing* thing = free_thing(race);
    if (b.out || b.finished || !thing) {
        return;
    }
    *thing = {};
    thing->kind = BoatThingKind::box;
    thing->progress = course_wrap(race, b.progress + 13 * race.dist_per_unit);
    thing->pos = path_point(stage.race.path, thing->progress);
    thing->pos.x += 2 * random_unit(world) - 1;
    thing->pos.z += 2 * random_unit(world) - 1;
    thing->pos.y -= 0.5f;
    thing->prev_pos = thing->pos;
    thing->size = 0.6f;
    thing->steps = box_life;
    thing->owner = static_cast<std::int8_t>(ahead_of);
    thing->target = -1;
    race.box_steps = box_every;
    add_cue(world, CueKind::boat, ahead_of, boat_cue_box_appear, thing->pos);
}

// decomp2: fn_14_16810: into the first free slot; the oldest drops when full
static void give_item(World& world, int index, BoatThing& box) {
    box.target = static_cast<std::int8_t>(index);
    box.state = BoatThingState::taken;
    box.hidden = 0;
    BoatRace& race = world.boat;
    Boater& b = race.boaters[static_cast<std::size_t>(index)];
    BoatItem item = plain_items[boat_random(world) % 3];
    if (b.place >= 2) {
        const float behind = race.boaters[race.by_place[0]].distance - b.distance;
        if (static_cast<float>(boat_random(world)) / 32768 < 0.02f * (behind - 10)) {
            item = catch_up_items[boat_random(world) % 6];
        }
    }
    for (BoatItem& held : b.held) {
        if (held == BoatItem::none) {
            held = item;
            b.box_flash = 30;
            add_cue(world, CueKind::boat, index, boat_cue_box, world.balls[static_cast<std::size_t>(index)].pos);
            return;
        }
    }
    std::rotate(b.held.begin(), b.held.begin() + 1, b.held.end());
    b.held[2] = item;
    b.box_flash = 30;
    add_cue(world, CueKind::boat, index, boat_cue_box, world.balls[static_cast<std::size_t>(index)].pos);
}

static Vec3 nose(const Boater& b) {
    return {-sine(b.rot_y), 0, -cosine(b.rot_y)};
}

// decomp2: fn_14_A588: the boat most nearly ahead within 40, nearer counting more
static int pick_target(const World& world, int index) {
    const BoatRace& race = world.boat;
    const Ball& own = world.balls[static_cast<std::size_t>(index)];
    const Vec3 fwd = nose(race.boaters[static_cast<std::size_t>(index)]);
    int best = -1;
    float best_score = 0;
    for (int i = 0; i < max_players; ++i) {
        const Boater& b = race.boaters[static_cast<std::size_t>(i)];
        if (i == index || b.out || b.finished || b.hit_steps > 0) {
            continue;
        }
        Vec3 to = world.balls[static_cast<std::size_t>(i)].pos - own.pos;
        const float far = normalize(to);
        const float facing = dot(to, fwd);
        if (far > 40 || facing <= 0.17f) {
            continue;
        }
        const float score = facing * (1 - far / 40);
        if (score > best_score) {
            best_score = score;
            best = i;
        }
    }
    return best;
}

// decomp2: fn_14_9064: the first held item, fired or used
void use_boat_item(World& world, int index) {
    BoatRace& race = world.boat;
    Boater& b = race.boaters[static_cast<std::size_t>(index)];
    const BoatItem item = b.held[0];
    if (item == BoatItem::none || b.item_wait > 0 || b.finished) {
        return;
    }
    b.held = {b.held[1], b.held[2], BoatItem::none};
    b.item_wait = item_gap;
    const Ball& ball = world.balls[static_cast<std::size_t>(index)];
    if (item == BoatItem::power) {
        b.power_steps = static_cast<std::uint16_t>(std::min(b.power_steps + boat_power_steps, 3 * boat_power_steps));
        add_cue(world, CueKind::boat, index, boat_cue_power, ball.pos);
        return;
    }
    BoatThing* thing = free_thing(race);
    if (!thing) {
        return;
    }
    const Vec3 fwd = nose(b);
    *thing = {};
    thing->kind = item == BoatItem::torpedo ? BoatThingKind::torpedo
                  : item == BoatItem::vortex ? BoatThingKind::vortex
                                             : BoatThingKind::whale;
    thing->pos = thing->prev_pos = ball.pos + fwd * (1.1f * 0.86f * b.scale);
    thing->vel = Vec3{ball.vel.x, 0, ball.vel.z} + fwd * torpedo_speed;
    thing->size = item == BoatItem::whale ? 2.2f : 1.0f;
    thing->spin = item == BoatItem::vortex ? 0 : arc_tangent(thing->vel.x, thing->vel.z);
    thing->steps = fired_life;
    thing->home_wait = 12;
    thing->solid = 1;
    thing->owner = static_cast<std::int8_t>(index);
    thing->target = static_cast<std::int8_t>(pick_target(world, index));
    add_cue(world, CueKind::boat, index, boat_cue_fire, ball.pos);
}

// decomp2: fn_14_171E0, fn_14_18160, fn_14_9A74: a torpedo rolls the boat over, the whale turns it round
static void hit_boat(World& world, int index, BoatThingKind kind) {
    Boater& b = world.boat.boaters[static_cast<std::size_t>(index)];
    Ball& ball = world.balls[static_cast<std::size_t>(index)];
    switch (kind) {
    case BoatThingKind::torpedo:
        b.hit_by = BoatItem::torpedo;
        b.hit_steps = 120;
        b.spin = 0x800;
        break;
    case BoatThingKind::whale:
        b.hit_by = BoatItem::whale;
        b.hit_steps = 300;
        b.spin_angle = 0;
        ball.vel.x = ball.vel.z = 0;
        break;
    case BoatThingKind::vortex:
    case BoatThingKind::box:
    case BoatThingKind::none:
        return;
    }
    add_cue(world, CueKind::boat, index, kind == BoatThingKind::whale ? boat_cue_whale : boat_cue_hit, ball.pos);
}

// decomp2: fn_14_9F18: computers look every 15 steps
static void computers_use(World& world) {
    BoatRace& race = world.boat;
    for (int i = 0; i < max_players; ++i) {
        Boater& b = race.boaters[static_cast<std::size_t>(i)];
        if (!b.cpu || b.out || b.finished || b.held[0] == BoatItem::none || (race.steps + i) % 15 != 0) {
            continue;
        }
        if (b.held[0] == BoatItem::power) {
            use_boat_item(world, i);
            continue;
        }
        const Vec3 fwd = nose(b);
        for (int j = 0; j < max_players; ++j) {
            const Boater& other = race.boaters[static_cast<std::size_t>(j)];
            if (j == i || other.out || other.cpu || other.place > b.place) {
                continue;
            }
            Vec3 to = world.balls[static_cast<std::size_t>(j)].pos - world.balls[static_cast<std::size_t>(i)].pos;
            const float far = normalize(to);
            if (far < 40 && dot(to, fwd) > 0.98f && boat_random(world) % 10 != 0) {
                use_boat_item(world, i);
                break;
            }
        }
    }
}

// how far the point is under the water; far below 0 with no water
static float under_water(const World& world, const Stage& stage, Vec3 pos) {
    float water_y = 0;
    Vec3 normal;
    return find_water(world, stage, pos, water_y, normal) ? water_y - pos.y : -100.0f;
}

static void bump_stage(const World& world, const Stage& stage, BoatThing& thing, float radius) {
    BallBody body = {};
    body.pos = thing.pos;
    body.prev_pos = thing.prev_pos;
    body.vel = thing.vel;
    body.radius = radius;
    body.gravity = item_gravity;
    body.bounce = 0.01f;
    body.friction = 0.01f;
    collide_boat_stage(world, stage, body);
    thing.pos = body.pos;
    thing.vel = body.vel;
}

static void start_whirl(World& world, const Stage& stage, Vec3 pos, int owner) {
    for (BoatWhirl& whirl : world.boat.whirls) {
        if (whirl.steps > 0) {
            continue;
        }
        float water_y = 0;
        Vec3 normal;
        whirl.dip = find_water(world, stage, pos, water_y, normal) ? 1 : 0;
        whirl.pos = {pos.x, whirl.dip ? water_y : pos.y, pos.z};
        whirl.steps = boat_whirl_steps;
        whirl.owner = static_cast<std::int8_t>(owner);
        add_cue(world, CueKind::boat, std::max(owner, 0), boat_cue_whirl, whirl.pos);
        return;
    }
}

// decomp2: fn_14_16168: grows, floats along the course toward the nearest boat; taken, flies up and shrinks
static void step_box(World& world, const Stage& stage, BoatThing& thing) {
    BoatRace& race = world.boat;
    switch (thing.state) {
    case BoatThingState::grow:
        thing.radius += thing.size / 30;
        if (thing.radius >= thing.size) {
            thing.radius = thing.size;
            thing.state = BoatThingState::go;
        }
        [[fallthrough]];
    case BoatThingState::go:
        if (thing.steps >= 60) {
            // the original measures ball 0 every time round (its loop never moves on): ours the nearest
            int nearest = 0;
            float best = 10000;
            for (int i = 0; i < race.boats; ++i) {
                const Vec3 d = world.balls[static_cast<std::size_t>(i)].pos - thing.pos;
                const float far = sum_of_squares(d);
                if (!race.boaters[static_cast<std::size_t>(i)].out && far < best) {
                    nearest = i;
                    best = far;
                }
            }
            const bool near = best < 9;
            const int to = near ? nearest : std::max<int>(thing.owner, 0);
            const float k = near ? 1.0f + 60.0f / 60.0f : 3.0f / 60.0f;
            Vec3 d = world.balls[static_cast<std::size_t>(to)].pos - thing.pos;
            d.y = 0;
            normalize(d);
            const float toward = dot(d, thing.vel);
            if (toward < 0) {
                thing.vel = thing.vel + d * (-toward * k);
            }
            thing.progress = course_wrap(race, thing.progress + 6.0f / 60.0f * race.dist_per_unit);
            Vec3 pull = path_point(stage.race.path, thing.progress) - thing.pos;
            pull = with_length(pull, 0.2f * item_gravity);
            thing.vel.x += pull.x;
            thing.vel.y -= item_gravity;
            thing.vel.z += pull.z;
        } else {
            thing.vel.y -= 1.4f * item_gravity;
            thing.hidden = (thing.steps & 8) ? 1 : 0;
        }
        break;
    case BoatThingState::taken:
        thing.vel.x = thing.vel.z = 0;
        thing.pos.y = 1 + world.balls[static_cast<std::size_t>(thing.target)].pos.y;
        thing.steps = 60;
        thing.state = BoatThingState::rise;
        [[fallthrough]];
    case BoatThingState::rise: {
        const Vec3 over = world.balls[static_cast<std::size_t>(thing.target)].pos;
        thing.pos.x = over.x;
        thing.pos.z = over.z;
        thing.vel.y += 0.5f * item_gravity;
        thing.radius = std::max(thing.radius - thing.size / 30, 0.0f);
        if (thing.steps <= 1) {
            thing.kind = BoatThingKind::none;
            return;
        }
        break;
    }
    case BoatThingState::burst:
    case BoatThingState::shrink:
        break;
    }
    // it floats
    const float h = under_water(world, stage, thing.pos - Vec3{0, thing.radius, 0});
    if (h >= 0) {
        if (h < thing.radius) {
            const float r2 = thing.radius * thing.radius;
            thing.vel.y += 0.011f * ((r2 - (thing.radius - h) * (thing.radius - h)) / r2);
        } else {
            thing.vel.y += 0.011f;
        }
        thing.vel = thing.vel * item_water_drag;
    } else {
        thing.vel = thing.vel * item_air_drag;
    }
    thing.spin = static_cast<Angle>(thing.spin + (thing.state == BoatThingState::rise ? 0x600 : 0x300));
    thing.pos = thing.pos + thing.vel;
    bump_stage(world, stage, thing, thing.radius);
    if (thing.state != BoatThingState::go) {
        return;
    }
    // taken by the first boat touching it
    for (int i = 0; i < race.boats; ++i) {
        const Boater& b = race.boaters[static_cast<std::size_t>(i)];
        const float reach = 0.86f * b.scale / boat_size_full + thing.radius;
        if (b.out || distance(world.balls[static_cast<std::size_t>(i)].pos, thing.pos) > reach) {
            continue;
        }
        if (b.finished) {
            thing.steps = 60;
            continue;
        }
        give_item(world, i, thing);
        return;
    }
}

// decomp2: fn_14_16B90, fn_14_173B4, fn_14_17B64: grows, floats, homes on its target; hitting a boat or
// the stage, or after a second, it bursts (the vortex leaving a whirlpool)
static void step_fired(World& world, const Stage& stage, BoatThing& thing) {
    BoatRace& race = world.boat;
    const float h = under_water(world, stage, thing.pos - Vec3{0, thing.radius, 0});
    switch (thing.state) {
    case BoatThingState::grow:
        thing.radius += thing.size / 6;
        if (thing.radius >= thing.size) {
            thing.radius = thing.size;
            thing.state = BoatThingState::go;
        }
        [[fallthrough]];
    case BoatThingState::go:
        if (thing.steps == 2) {
            thing.state = BoatThingState::burst;
            return;
        }
        break;
    case BoatThingState::burst:
        if (thing.kind == BoatThingKind::vortex && h > -0.5f) {
            start_whirl(world, stage, thing.pos, thing.owner);
        }
        add_cue(world, CueKind::boat, std::max<int>(thing.owner, 0), boat_cue_burst, thing.pos);
        thing.steps = 6;
        thing.vel = thing.vel * 0.01f;
        thing.state = BoatThingState::shrink;
        [[fallthrough]];
    case BoatThingState::shrink:
        thing.radius -= thing.size / 6;
        if (thing.radius < 0 || thing.steps == 1) {
            thing.kind = BoatThingKind::none;
        }
        return;
    case BoatThingState::taken:
    case BoatThingState::rise:
        break;
    }
    thing.home_wait = static_cast<std::int16_t>(std::max(thing.home_wait - 1, 0));
    if (h >= 0) {
        thing.vel = thing.vel * item_water_drag;
        thing.vel.y += 0.05f * item_gravity;
    } else {
        thing.vel = thing.vel * item_air_drag;
        thing.vel.y -= item_gravity;
    }
    if (thing.kind == BoatThingKind::vortex) {
        thing.spin = static_cast<Angle>(thing.spin + 0x1800);
    }
    if (thing.target >= 0 && thing.home_wait == 0 && !race.boaters[static_cast<std::size_t>(thing.target)].finished) {
        const Vec3 at = world.balls[static_cast<std::size_t>(thing.target)].pos;
        Vec3 to = at - thing.pos;
        normalize(to);
        Vec3 dir = thing.vel;
        normalize(dir);
        Vec3 axis = cross(dir, to);
        const float s = std::min(normalize(axis), 1.0f);
        const int turn = std::min(to_int(0.03f * static_cast<float>(arc_tangent(s, square_root(1 - s * s)))), 0x400);
        if (turn != 0) {
            thing.vel = transform_vector(to_mtx(quat_from_axis(axis, static_cast<Angle>(turn))), thing.vel);
        }
        thing.vel.y += 0.02f * (at.y - thing.pos.y);
    }
    if (thing.kind != BoatThingKind::vortex) {
        thing.spin = static_cast<Angle>(arc_tangent(thing.vel.x, thing.vel.z));
    }
    thing.pos = thing.pos + thing.vel;
    if (thing.solid) {
        const Vec3 before = thing.pos;
        bump_stage(world, stage, thing, 0.5f);
        if (before.x != thing.pos.x || before.y != thing.pos.y || before.z != thing.pos.z) {
            thing.state = BoatThingState::burst;
            thing.solid = 0;
            return;
        }
    }
    for (int i = 0; i < race.boats; ++i) {
        const Boater& b = race.boaters[static_cast<std::size_t>(i)];
        if (i == thing.owner || b.out || b.finished) {
            continue;
        }
        if (distance(world.balls[static_cast<std::size_t>(i)].pos, thing.pos) < 0.86f * b.scale / boat_size_full + thing.radius) {
            hit_boat(world, i, thing.kind);
            thing.state = BoatThingState::burst;
            thing.solid = 0;
            return;
        }
    }
}

// decomp2: fn_14_15CA0: boxes push each other apart
static void part_boxes(BoatRace& race) {
    for (std::size_t i = 0; i + 1 < race.things.size(); ++i) {
        BoatThing& a = race.things[i];
        if (a.kind != BoatThingKind::box) {
            continue;
        }
        for (std::size_t j = i + 1; j < race.things.size(); ++j) {
            BoatThing& b = race.things[j];
            const float reach = a.radius + b.radius;
            if (b.kind != BoatThingKind::box || sum_of_squares(a.pos - b.pos) > reach * reach) {
                continue;
            }
            const Vec3 mid = a.pos + (b.pos - a.pos) * 0.5f;
            Vec3 push_a = {0, 0, 0}, push_b = {0, 0, 0};
            Vec3 na = a.pos - mid;
            normalize(na);
            a.pos = mid + na * a.radius;
            const float da = dot(na, a.vel);
            if (da < 0) {
                a.vel = a.vel + na * -da;
                push_b = na * (da * 0.3f);
            }
            Vec3 nb = b.pos - mid;
            normalize(nb);
            b.pos = mid + nb * b.radius;
            const float db = dot(nb, b.vel);
            if (db < 0) {
                b.vel = b.vel + nb * -db;
                push_a = nb * (db * 0.3f);
            }
            a.vel = a.vel + push_a;
            b.vel = b.vel + push_b;
        }
    }
}

// decomp2: fn_14_9A74's dip. decomp2: fn_14_23F98
float whirl_dip(const BoatRace& race, Vec3 pos, Vec3* normal) {
    float h = 0;
    Vec3 d = normal ? *normal : Vec3{0, 1, 0};
    for (const BoatWhirl& whirl : race.whirls) {
        if (h > 3 || h < -3) {
            break;
        }
        if (whirl.steps <= 0 || !whirl.dip) {
            continue;
        }
        const float dx = whirl.pos.x - pos.x, dz = whirl.pos.z - pos.z;
        const float far = square_root(dx * dx + dz * dz);
        if (far >= whirl_radius) {
            continue;
        }
        const float s = sine(to_int(static_cast<float>(whirl.steps << 15) / static_cast<float>(boat_whirl_steps)));
        const float factor = 1 - far / whirl_radius;
        const float wave = whirl_depth * s;
        h += wave * factor;
        if (normal && far > 0) {
            d.x -= 0.1f * wave * (dx / far);
            d.z -= 0.1f * wave * (dz / far);
        }
    }
    if (normal) {
        normalize(d);
        *normal = d;
    }
    return std::clamp(h, -3.0f, 3.0f);
}

// decomp2: fn_14_23830: a boat near another's whirlpool keeps its speed toward the middle and is pushed round
void pull_to_whirls(World& world, int index) {
    Boater& b = world.boat.boaters[static_cast<std::size_t>(index)];
    Ball& ball = world.balls[static_cast<std::size_t>(index)];
    for (const BoatWhirl& whirl : world.boat.whirls) {
        if (whirl.steps <= 0 || whirl.owner == index || b.depth < 0) {
            continue;
        }
        Vec3 d = whirl.pos - ball.pos;
        if (normalize(d) > whirl_radius) {
            continue;
        }
        const float toward = dot(d, ball.vel);
        if (toward < 0) {
            ball.vel = ball.vel + d * (0.5f * -toward);
        }
        Mtx m = identity();
        rotate_y(m, whirl_rot);
        b.thrust = b.thrust + transform_vector(m, d) * whirl_pow;
    }
}

void step_boat_items(World& world, const Stage& stage) {
    BoatRace& race = world.boat;
    for (BoatWhirl& whirl : race.whirls) {
        whirl.steps = static_cast<std::int16_t>(std::max(whirl.steps - 1, 0));
    }
    if (race.phase != BoatPhase::race && race.phase != BoatPhase::finish) {
        return;
    }
    if (world.boat_rules.items && race.phase == BoatPhase::race && race.box_steps == 0) {
        spawn_item_box(world, stage);
    }
    part_boxes(race);
    for (BoatThing& thing : race.things) {
        if (thing.kind == BoatThingKind::none) {
            continue;
        }
        thing.prev_pos = thing.pos;
        thing.steps = static_cast<std::int16_t>(std::max(thing.steps - 1, 0));
        if (thing.kind == BoatThingKind::box) {
            step_box(world, stage, thing);
        } else {
            step_fired(world, stage, thing);
        }
    }
    if (world.boat_rules.items) {
        computers_use(world);
    }
}
