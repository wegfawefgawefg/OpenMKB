// Monkey Race 2's items: held as bits, several going at once, and the hits they leave on a racer.
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/stage.hpp"
#include "world/collide.hpp"
#include "world/race_courses.hpp"
#include "world/step.hpp"

#include <algorithm>

inline constexpr float race2_drag = 0.997f;        // decomp2: race2AirResist
inline constexpr float aim_range = 40;
inline constexpr std::int16_t gacha_needed = 3000; // LEVER GACHA
inline constexpr float gravity_bomb = 3;           // GRAV BOMB SCALE
inline constexpr float gravity_drag = 0.92f;       // GRAV AIR RESIST
inline constexpr float speed_star = 250;           // SPEED STAR
inline constexpr std::uint16_t hits_that_hold = hit2_float | hit2_shape | hit2_thrown | hit2_gravity;

static bool has(std::uint16_t bits, std::uint16_t bit) {
    return (bits & bit) != 0;
}

static std::uint16_t bit_of(int n) {
    return static_cast<std::uint16_t>(1u << n);
}

void start_racer2(Racer& racer) {
    racer.gravity = 1;
    racer.slip = 0;
    racer.size = 1;
    racer.item_steps = {};
    racer.items_on = racer.items_was = racer.items_asked = 0;
    racer.hits_on = racer.hits_was = racer.hits_new = 0;
    racer.held2 = {};
    racer.use_wait = racer.gacha = 0;
    racer.gacha_x = racer.gacha_y = 0;
    racer.rocket_steps = racer.shell_steps = 0;
    racer.hunt_upto = racer.hunt_next = 0;
    racer.hunt_order = {};
    racer.rocket_stick = {};
    racer.drag = race2_drag;
}

// the hits the original slows to 90 km/h first
static void slow_to_90(Ball& ball) {
    if (sum_of_squares(ball.vel) > 0.17361111f) {
        ball.vel = with_length(ball.vel, 0.41666666f);
    }
}

// who a shot fired that way goes for, -1 for nobody. decomp2: race2_fire_item
static int find_target2(const World& world, int index, Vec3 way) {
    int target = -1;
    float best = -1;
    for (int i = 0; i < max_players; ++i) {
        const Vec3 to = world.balls[i].pos - world.balls[index].pos;
        const float away = length(to);
        if (i == index || world.race.racers[i].out || away > aim_range || dot_normalized(way, to) < 0) {
            continue;
        }
        const float score = dot_normalized(way, to) * (1.0f - away / aim_range);
        if (score > best) {
            best = score;
            target = i;
        }
    }
    return target;
}

// decomp2: race2_fire_item
void fire2(World& world, int index, RaceItemKind kind) {
    const Racer& racer = world.race.racers[index];
    const Ball& ball = world.balls[index];
    RaceItem* shot = add_race_item(world, kind, index);
    if (!shot) {
        return;
    }
    race_sound(world, index, 0xE2);
    Vec3 way;
    if (!racer.cpu) {
        Mtx m = identity();
        rotate_y(m, world.players[index].camera.rot.y);
        way = transform_vector(m, {0, 0, -1});
    } else if (length(ball.vel) > 0) {
        way = ball.vel;
    } else {
        way = transform_vector(to_mtx(ball.monkey), {0, 0, -1});
    }
    shot->pos = shot->prev_pos = ball.pos;
    shot->vel = ball.vel + with_length(way, 0.8f);
    shot->rot_vel = {0x300, 0x300, 0x300};
    if (kind == RaceItemKind::ice) {
        shot->rot_vel = {0, 0x300, 0};
    }
    shot->steps_left = 60;
    shot->own_steps = 180;
    shot->home_wait = 5;
    shot->turn_rate = 1;
    if (racer.cpu) {
        way = shot->vel;
    } else if (dot(way, shot->vel) < 0) {
        return;
    }
    shot->target = static_cast<std::int8_t>(find_target2(world, index, way));
}

// decomp2: race2_drop_item
static void drop2(World& world, int index) {
    RaceItem* peel = add_race_item(world, RaceItemKind::peel, index);
    if (!peel) {
        return;
    }
    race_sound(world, index, 0xE2);
    peel->pos = peel->prev_pos = world.balls[index].pos;
    if (sum_of_squares(world.balls[index].vel) > 0) {
        peel->vel = with_length(world.balls[index].vel, 0.8f);
    }
    peel->steps_left = 7200;
    peel->own_steps = 180;
}

static bool goes_at_once(std::uint16_t item) {
    return item == item2_dash || item == item2_banana || item == item2_big || item == item2_hunter;
}

// speed items at once (or turn to one); a shot when a racer ahead is near and straight ahead.
// decomp2: race2_cpu_wants_item
static bool computer_wants(World& world, int index, bool& turn) {
    Race& race = world.race;
    const Racer& racer = race.racers[index];
    if ((world.tick + static_cast<std::uint32_t>(index) * 8) % 15 != 0) {
        return false;
    }
    if (goes_at_once(racer.held2[0])) {
        return true;
    }
    if (goes_at_once(racer.held2[1]) || goes_at_once(racer.held2[2])) {
        turn = true;
        return false;
    }
    const bool human_leads = !race.racers[race.by_place[0]].cpu;
    for (int i = 0; i < max_players; ++i) {
        Racer& other = race.racers[i];
        if (i == index || other.out || other.finished || other.respawning || other.state == RacerState::fallen ||
            (other.cpu && human_leads && random_part(world) < 0.95f) ||
            other.hits_on != 0 || other.place > racer.place || other.aim_wait > 0) {
            continue;
        }
        const Vec3 to = world.balls[i].pos - world.balls[index].pos;
        if (length(to) > aim_range || random_part(world) > 0.9f) {
            continue;
        }
        if (dot_normalized(world.balls[index].vel, to) >= 0.980785f) {
            other.aim_wait = 60;
            return true;
        }
    }
    return false;
}

// Y turns the held items round, A uses the first. decomp2: race2_ball_item_buttons, race2_ball_items
void use_items2(World& world, int index) {
    Racer& racer = world.race.racers[index];
    const Player& player = world.players[index];
    const std::uint32_t pressed = player.input.held & ~player.last_input.held;
    bool turn = !racer.cpu && (pressed & button_y) != 0;
    bool use = false;
    if (racer.held2[0] != 0 && racer.use_wait <= 0) {
        use = racer.cpu ? computer_wants(world, index, turn) : (pressed & button_a) != 0;
    }
    if (turn) {
        const std::uint16_t first = racer.held2[0];
        racer.held2 = {racer.held2[1], racer.held2[2], 0};
        *std::find(racer.held2.begin(), racer.held2.end(), std::uint16_t{0}) = first;
    }
    if (use) {
        racer.items_asked |= racer.held2[0];
        racer.held2 = {racer.held2[1], racer.held2[2], 0};
    }
}

// decomp2: race2_item_update
static void step_item(World& world, int index, int n) {
    Race& race = world.race;
    Racer& racer = race.racers[index];
    const std::uint16_t bit = bit_of(n);
    if (has(racer.items_asked, bit)) {
        racer.items_asked &= static_cast<std::uint16_t>(~bit);
        racer.items_on |= bit;
        racer.use_wait = 5;
        if (bit == item2_dash) {
            if (!racer.cpu) {
                racer.mark_steps = 20;
            }
            race_sound(world, index, 0x52, 5);
            race_sound(world, index, 0xD3);
            racer.item_steps[0] = static_cast<std::int16_t>(std::min(racer.item_steps[0] + 360, 0x7FFF));
        } else if (bit == item2_big) {
            if (racer.item_steps[5] < 120) {
                race_sound(world, index, 0xD8, 5);
            }
            race_sound(world, index, 0x52);
            racer.item_steps[5] = static_cast<std::int16_t>(std::min(racer.item_steps[5] + 480, 0x7FFF));
        } else if (bit == item2_hunter) {
            racer.hunt_order = race.by_place;
            racer.hunt_upto = static_cast<std::uint8_t>(std::max(racer.place - 1, 0));
            racer.item_steps[6] = 600;
            racer.hunt_next = 0;
        }
    }
    // fired or dropped at once
    if (!has(racer.items_was, bit) && has(racer.items_on, bit)) {
        switch (bit) {
        case item2_banana:
            drop2(world, index);
            break;
        case item2_throw_shot:
            fire2(world, index, RaceItemKind::bomb);
            break;
        case item2_float_shot:
            fire2(world, index, RaceItemKind::ice);
            break;
        case item2_shape_shot:
            fire2(world, index, RaceItemKind::icosahedron);
            break;
        case item2_gravity:
            fire2(world, index, RaceItemKind::gravity);
            break;
        default:
            break;
        }
        if (bit != item2_dash && bit != item2_big && bit != item2_hunter) {
            racer.items_on &= static_cast<std::uint16_t>(~bit);
        }
    }
    if (has(racer.items_on, bit)) {
        if (bit == item2_big) {
            const float grow = 0.008333334f;
            racer.size = racer.item_steps[5] < 120 ? std::max(racer.size - grow, 1.0f) : std::min(racer.size + grow, 2.0f);
        } else if (bit == item2_hunter && racer.item_steps[6] % 10 == 0) {
            race_sound(world, index, 0xE2);
            const int next = racer.hunt_next;
            if (next < racer.hunt_upto) {
                race.racers[racer.hunt_order[static_cast<std::size_t>(next)] % max_players].hits_new |= hit2_strike;
            }
            racer.hunt_next = static_cast<std::uint8_t>(next + 1);
            if (racer.hunt_next >= count_racers(race) - 1) {
                racer.item_steps[6] = 0;
            }
        }
        if (racer.item_steps[static_cast<std::size_t>(n)] <= 0) {
            racer.items_on &= static_cast<std::uint16_t>(~bit);
        }
    }
    if (has(racer.items_was, bit) && !has(racer.items_on, bit)) {
        if (bit == item2_big) {
            racer.size = 1;
        }
        racer.item_steps[static_cast<std::size_t>(n)] = 0;
    }
}

// decomp2: race2_hit_update
static void step_one_hit(World& world, const Stage& stage, int index, int n, const std::vector<Vec3>& shape) {
    Racer& racer = world.race.racers[index];
    Ball& ball = world.balls[index];
    const std::uint16_t bit = bit_of(n);
    std::int16_t& steps = racer.item_steps[static_cast<std::size_t>(n)];
    if (has(racer.hits_new, bit)) {
        racer.hits_new &= static_cast<std::uint16_t>(~bit);
        racer.hits_on |= bit;
        if (bit != hit2_strike) {
            race_sound(world, index, 0x1C, 5);
        }
        switch (bit) {
        case hit2_wobble:
            steps = 60;
            race_sound(world, index, 0xD7);
            slow_to_90(ball);
            break;
        case hit2_thrown:
            slow_to_90(ball);
            racer.flash_steps = 1;
            racer.flash_pos = ball.pos;
            ball.vel = ball.vel + thrown_push(world, 30.0f * ball_gravity);
            steps = 300;
            race_sound(world, index, 0x10B, 5);
            break;
        case hit2_float:
            if (!has(racer.hits_was, hit2_float)) {
                racer.shell_steps = 30;
            }
            steps = 420;
            racer.cube = cube_on_floor(world, stage, ball);
            racer.push = 0.25f;
            ball.vel.y += 15.0f * ball_gravity;
            race_sound(world, index, 0xD9);
            break;
        case hit2_shape:
            if (!has(racer.hits_was, hit2_shape)) {
                racer.shell_steps = 30;
            }
            steps = 480;
            ball.vel.y += 10.0f * ball_gravity;
            race_sound(world, index, 0xD9);
            break;
        case hit2_gravity:
            steps = 480;
            ball.vel.y += 10.0f * ball_gravity;
            race_sound(world, index, 0xD9);
            break;
        default:
            break;
        }
    }
    if (bit == hit2_strike && !has(racer.hits_was, bit) && has(racer.hits_on, bit)) {
        if (racer.finished) {
            racer.hits_on &= static_cast<std::uint16_t>(~bit);
        } else {
            steps = 60;
        }
    }
    if (has(racer.hits_on, bit)) {
        switch (bit) {
        case hit2_wobble: // faster and faster, weaving
            if (racer.ground_steps > 5) {
                ball.vel.x += 0.01f * ball.vel.x;
                ball.vel.z += 0.01f * ball.vel.z;
                Mtx m = identity();
                rotate_y(m, to_int(500.0f * sine(static_cast<int>(world.tick * 1500 & 0xFFFF))));
                ball.vel = transform_vector(m, ball.vel);
            }
            break;
        case hit2_thrown: // bounces where it lands, less and less
            if (ball.on_ground) {
                ball.vel = ball.vel + thrown_push(world, 0.5f * (30.0f * ball_gravity) * static_cast<float>(steps) / 300.0f);
            }
            break;
        case hit2_float: {
            if (racer.ground_steps == 5 || steps % 30 == 0) {
                race_sound(world, index, 0x12A);
            }
            const Quat to = cube_on_floor(world, stage, ball);
            Quat from = racer.cube;
            if (from.x * to.x + from.y * to.y + from.z * to.z + from.w * to.w < 0) {
                from = {-from.x, -from.y, -from.z, -from.w};
            }
            racer.cube = {from.x + (to.x - from.x) * 0.1f, from.y + (to.y - from.y) * 0.1f,
                          from.z + (to.z - from.z) * 0.1f, from.w + (to.w - from.w) * 0.1f};
            normalize(racer.cube);
            Mtx m = to_mtx(ball.monkey);
            rotate_y(m, 0x800);
            ball.monkey = to_quat(m);
            break;
        }
        case hit2_shape:
            rest_on_shape(world, index, shape);
            break;
        case hit2_strike:
            if (steps == 0) {
                racer.hits_new |= hit2_thrown;
            }
            break;
        case hit2_gravity:
            if (steps > 480 - 180) {
                const float part = static_cast<float>(480 - steps) / 180.0f;
                racer.gravity = 1.0f + (gravity_bomb - 1.0f) * part;
                racer.drag = 1.0f + (gravity_drag - 1.0f) * part;
            } else {
                racer.gravity = gravity_bomb;
                racer.drag = gravity_drag;
            }
            break;
        default:
            break;
        }
        if (steps <= 0) {
            racer.hits_on &= static_cast<std::uint16_t>(~bit);
        }
    }
    if (has(racer.hits_was, bit) && !has(racer.hits_on, bit)) {
        if (bit == hit2_float) {
            racer.shell_steps = 30;
            racer.push = 1;
        } else if (bit == hit2_shape) {
            racer.shell_steps = 30;
        } else if (bit == hit2_gravity) {
            racer.gravity = 1;
            racer.drag = race2_drag;
        }
        steps = 0;
    }
}

// waggling the stick shakes a hit off. decomp2: race2_gacha
static bool shaken_off(World& world, int index) {
    Racer& racer = world.race.racers[index];
    const PadInput& pad = world.players[index].input;
    racer.gacha = static_cast<std::int16_t>(std::min(racer.gacha + std::abs(pad.stick_x - racer.gacha_x) +
                                                         std::abs(pad.stick_y - racer.gacha_y), 0x7FFF));
    racer.gacha_x = pad.stick_x;
    racer.gacha_y = pad.stick_y;
    return racer.gacha > gacha_needed;
}

// what's left of each, the items and hits going. decomp2: race2_ball_timers, race2_ball_items
void step_items2(World& world, const Stage& stage, int index, const std::vector<Vec3>& shape) {
    Racer& racer = world.race.racers[index];
    for (std::int16_t& steps : racer.item_steps) {
        steps = static_cast<std::int16_t>(std::max(steps - 1, 0));
    }
    racer.use_wait = static_cast<std::int16_t>(std::max(racer.use_wait - 1, 0));
    racer.rocket_steps = static_cast<std::uint8_t>(std::max(racer.rocket_steps - 1, 0));
    racer.shell_steps = static_cast<std::uint8_t>(std::max(racer.shell_steps - 1, 0));

    // a float and a shape at once: one of them
    if (racer.hits_new != 0) {
        if ((racer.hits_new & (hit2_float | hit2_shape)) == (hit2_float | hit2_shape)) {
            racer.hits_new &= static_cast<std::uint16_t>(~((race_random(world) & 1) ? hit2_float : hit2_shape));
        }
        if (has(racer.hits_new, hit2_float) && has(racer.hits_on, hit2_shape)) {
            racer.hits_on &= static_cast<std::uint16_t>(~hit2_shape);
        } else if (has(racer.hits_new, hit2_shape) && has(racer.hits_on, hit2_float)) {
            racer.hits_on &= static_cast<std::uint16_t>(~hit2_float);
        }
        if (!racer.cpu) {
            racer.gacha = 0;
            racer.gacha_x = world.players[index].input.stick_x;
            racer.gacha_y = world.players[index].input.stick_y;
        }
    }
    const bool driving = racer.state == RacerState::drive;
    bool free = false;
    if (driving && !racer.cpu && racer.hits_on != 0 && shaken_off(world, index)) {
        free = true;
        racer.hits_on &= hit2_strike;
    }
    for (int n = 0; n < race2_bits; ++n) {
        step_item(world, index, n);
        step_one_hit(world, stage, index, n, shape);
    }
    if (driving && has(racer.hits_was, hits_that_hold) && !has(racer.hits_on, hits_that_hold)) {
        free = true;
    }
    if (free) {
        race_sound(world, index, 0x168);
    }

    // what game 1's code and the view go by
    racer.star_steps = has(racer.items_on, item2_dash) ? static_cast<std::uint16_t>(racer.item_steps[0]) : 0;
    racer.hit_by = has(racer.hits_on, hit2_float)   ? RacePower::ice
                   : has(racer.hits_on, hit2_shape)  ? RacePower::icosahedron
                   : has(racer.hits_on, hit2_thrown) ? RacePower::bomb
                   : has(racer.hits_on, hit2_wobble) ? RacePower::peel
                                                     : RacePower::none;
    const int going = racer.hit_by == RacePower::ice ? 2 : racer.hit_by == RacePower::icosahedron ? 3
                      : racer.hit_by == RacePower::bomb ? 4 : 1;
    racer.hit_steps = racer.hit_by == RacePower::none ? 0 : static_cast<std::uint16_t>(racer.item_steps[static_cast<std::size_t>(going)]);
    if (!has(racer.hits_on, hit2_shape)) {
        racer.radius = ball_radius * racer.size;
    }
}

// rolling through a ring ends every hit. decomp2: race2_rings
void touch_rings(World& world, const Stage& stage, int index) {
    Racer& racer = world.race.racers[index];
    const Ball& ball = world.balls[index];
    for (const RacePlate& ring : stage.race.rings) {
        if (sum_of_squares(ball.pos - ring.pos) > 4) {
            continue;
        }
        const Vec3 at = inverse_point(placed(ring.pos, ring.rot), ball.pos);
        if (at.x < -1 || at.x > 1 || at.z < -1 || at.z > 1) {
            continue;
        }
        if (racer.hits_on != 0) {
            racer.hits_on = 0;
            race_sound(world, index, 0x52);
            if (!racer.cpu) {
                race_sound(world, index, 0xDC);
            }
        }
        return;
    }
}

// an item from a box: the further behind, the likelier a dash. decomp2: race2_box_collect
void take_box2(World& world, RaceItem& box, int index) {
    Race& race = world.race;
    Racer& racer = race.racers[index];
    if (box.kind == RaceItemKind::course_box) {
        race.course_boxes &= static_cast<std::uint8_t>(~(1u << (box.owner & 3)));
    }
    if (racer.finished) {
        box.state = RaceItemState::shrinking;
        box.state_steps = 15;
        return;
    }
    box.target = static_cast<std::int8_t>(index);
    box.state = RaceItemState::taken;
    box.vel.y = static_cast<float>(0.1875 * box.radius);
    box.vel = box.vel + world.balls[index].vel * 0.25f;
    box.rot_vel.y = static_cast<Angle>(box.rot_vel.y * 4);

    std::size_t slot = 2;
    if (racer.held2[2] != 0) {
        racer.held2 = {racer.held2[1], racer.held2[2], 0};
    } else {
        slot = static_cast<std::size_t>(std::find(racer.held2.begin(), racer.held2.end(), std::uint16_t{0}) -
                                        racer.held2.begin());
    }
    bool lucky = false;
    if (!racer.wrong_way && racer.place >= 2) {
        float gap = 0;
        for (int i = 0; i < racer.place; ++i) {
            gap += race.racers[race.by_place[static_cast<std::size_t>(i)]].total_dist - racer.total_dist;
        }
        gap /= static_cast<float>(racer.place);
        lucky = random_part(world) < gap / speed_star;
    }
    static constexpr std::uint16_t given[6] = {item2_float_shot, item2_throw_shot, item2_shape_shot,
                                               item2_banana,     item2_big,        item2_gravity};
    if (lucky) {
        const int chance = racer.cpu ? 7 : 3;
        racer.held2[slot] = (race_random(world) & chance) ? item2_dash : item2_hunter;
    } else {
        racer.held2[slot] = given[race_random(world) % 6];
    }
    racer.new_item_steps = 60;
    if (!racer.cpu) {
        race_sound(world, index, 0x39);
        race_sound(world, index, 0x20);
    }
}

// decomp2: race2_dropped_collect, race2_shot_collect
void hit_by_item2(World& world, RaceItem& item, int index) {
    Racer& racer = world.race.racers[index];
    const bool peel = item.kind == RaceItemKind::peel;
    if (item.owner == index || racer.shell_steps > 0 || has(racer.hits_on, hit2_thrown) || racer.finished ||
        (peel && racer.air_steps > 0 && racer.ground_steps <= 5)) {
        return;
    }
    // the big ball sends a shot back
    if (!peel && has(racer.items_on, item2_big)) {
        item.vel = item.vel * -0.95f;
        item.owner = static_cast<std::int8_t>(index);
        item.target = -1;
        item.own_steps = 180;
        return;
    }
    item.state = RaceItemState::taken;
    switch (item.kind) {
    case RaceItemKind::bomb:
        racer.hits_new |= hit2_thrown;
        break;
    case RaceItemKind::ice:
        racer.hits_new |= hit2_float;
        break;
    case RaceItemKind::icosahedron:
        racer.hits_new |= hit2_shape;
        break;
    case RaceItemKind::gravity:
        racer.hits_new |= hit2_gravity;
        break;
    default:
        racer.hits_new |= hit2_wobble;
        break;
    }
}

// a shot turns toward its target, a little less each step. decomp2: race2_shot_home
void home2(const World& world, RaceItem& item) {
    if (item.target < 0) {
        return;
    }
    if (has(world.race.racers[item.target].hits_on, hit2_thrown)) {
        item.target = -1;
        return;
    }
    Vec3 to = world.balls[item.target].pos - item.pos;
    const float away = normalize(to);
    Vec3 way = item.vel;
    normalize(way);
    Vec3 axis = cross(way, to);
    const float sin = std::min(normalize(axis), 1.0f);
    const int angle = arc_tangent(sin, square_root(1.0f - sin * sin));
    if (angle >= 0x2000) {
        item.target = -1;
        return;
    }
    if (item.home_wait > 0) {
        if (away < 3) {
            item.target = -1;
        }
        return;
    }
    const int turn = std::min(static_cast<int>(static_cast<float>(angle) * (0.1f * item.turn_rate)), 0x800);
    if (turn != 0) {
        item.vel = transform_vector(to_mtx(quat_from_axis(axis, static_cast<Angle>(turn))), item.vel);
    }
    item.turn_rate *= 0.95f;
}

static Vec3 course_box_pos(const Race& race, const Stage& stage, int box) {
    const RaceCourse& course = race_course(race.game, race.track);
    const Vec3 pos = path_point(stage.race.path, 10.0f * race.dist_per_unit);
    Vec3 step = path_point(stage.race.path, 11.0f * race.dist_per_unit) - pos;
    step.y = 0;
    step = with_length(step, 2);
    Mtx m = identity();
    rotate_y(m, 0x4000);
    step = transform_vector(m, step);
    return pos + step * (1.0f + course.box_row) - step * static_cast<float>(box);
}

// three across the track, 10 units in; one taken is back 3 s after. decomp2: race2_course_boxes_tick
void step_course_boxes(World& world, const Stage& stage) {
    Race& race = world.race;
    for (int i = 0; i < 3; ++i) {
        std::int16_t& steps = race.course_box_steps[static_cast<std::size_t>(i)];
        if (race.course_boxes & (1u << i)) {
            continue;
        }
        if (steps > 0) {
            steps -= 1;
            continue;
        }
        RaceItem* box = add_race_item(world, RaceItemKind::course_box, i);
        if (!box) {
            continue;
        }
        race.course_boxes |= static_cast<std::uint8_t>(1u << i);
        steps = 180;
        box->pos = course_box_pos(race, stage, i);
        box->pos.y += 3.5f;
        box->prev_pos = box->pos;
        box->radius = 0.05f;
        box->rot_vel.y = 0x300;
        box->steps_left = 600;
    }
}

// close behind another ball, less drag. decomp2: race2_slipstream
void step_slipstream(World& world) {
    Race& race = world.race;
    for (int i = 0; i < max_players; ++i) {
        Racer& racer = race.racers[i];
        racer.slip = 0;
        for (int j = 0; j < max_players && !racer.out; ++j) {
            if (j == i || race.racers[j].out) {
                continue;
            }
            const Vec3 vel = world.balls[j].vel;
            const Vec3 back = sum_of_squares(vel) > 0 ? with_length(vel, -1) : Vec3{0, 0, 0};
            Vec3 to = world.balls[i].pos - world.balls[j].pos;
            normalize(to);
            const float d = dot(back, to);
            if (d > 0.4f) {
                continue;
            }
            const float away = length(back * -d);
            const float radius = race.racers[j].radius;
            if (away > radius) {
                continue;
            }
            racer.slip = std::max(racer.slip, (1.0f - away / radius) * (1.0f - d / 25.0f));
        }
        racer.slip *= 0.4f * (1.0f - racer.drag);
    }
}

// stick back, then forward, as GO comes: a burst. Computers always get it.
// decomp2: race2_rocket_start_init, race2_rocket_start
void step_rocket(World& world) {
    constexpr int charge = 4, input = 2; // ROCKET CHARGE, ROCKET INPUT
    Race& race = world.race;
    if (race.rocket_steps <= 0) {
        return;
    }
    race.rocket_steps -= 1;
    const int steps = race.rocket_steps;
    if (steps >= charge && steps < charge + input + input) {
        return;
    }
    race.rocket_frame = static_cast<std::int8_t>(std::min(race.rocket_frame + 1, 7));
    for (int i = 0; i < max_players; ++i) {
        Racer& racer = race.racers[i];
        const PadInput& pad = world.players[i].input;
        if (racer.out || racer.cpu) {
            continue;
        }
        const float y = std::clamp(static_cast<float>(pad.stick_y) / 60.0f, -1.0f, 1.0f) * 127.0f;
        racer.rocket_stick[static_cast<std::size_t>(race.rocket_frame)] =
            pad.stick_x <= -5 || pad.stick_x >= 5 ? 0 : static_cast<std::int8_t>(y);
    }
    if (race.rocket_steps > 0) {
        return;
    }
    for (int i = 0; i < max_players; ++i) {
        Racer& racer = race.racers[i];
        if (racer.out) {
            continue;
        }
        bool got = true;
        for (int f = 0; f < 2 * charge && !racer.cpu; ++f) {
            got = got && racer.rocket_stick[static_cast<std::size_t>(f)] == (f < charge ? -127 : 127);
        }
        if (got) {
            racer.rocket_steps = 10;
            racer.mark_steps = 20;
            race_sound(world, i, 0x52, 5);
            race_sound(world, i, 0xD3);
        }
    }
}

// the leader pushes less as its lead grows, the others more as they fall behind. decomp2: race2_push_scale
float push_scale2(const World& world, int index) {
    const Race& race = world.race;
    const Racer& racer = race.racers[index];
    constexpr float length = 90, top = 0.95f, back = 1.12f; // ASSIST_LENGTH, ASSIST(TOP), ASSIST(BACK)
    if (count_racers(race) <= 1 || !race_has_handicap(world) || racer.cpu || racer.wrong_way || racer.lap_dist < 0) {
        return 1;
    }
    if (racer.place <= 1) {
        const float gap = racer.total_dist - race.racers[race.by_place[1]].total_dist;
        return gap > length ? top : top + (1.0f - top) * gap / length;
    }
    const float gap = race.racers[race.by_place[0]].total_dist - racer.total_dist;
    return gap > length ? back : 1.0f + (back - 1.0f) * gap / length;
}
