// Monkey Race's item boxes, and what is fired and dropped.
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/race_courses.hpp"
#include "world/step.hpp"

#include <algorithm>

inline constexpr float aim_range = 40;

RaceItem* add_race_item(World& world, RaceItemKind kind, int owner) {
    for (RaceItem& item : world.race.items) {
        if (item.kind == RaceItemKind::none) {
            item = {};
            item.kind = kind;
            item.state = RaceItemState::out;
            item.radius = 0.5f;
            item.owner = static_cast<std::int8_t>(owner);
            item.target = -1;
            return &item;
        }
    }
    return nullptr;
}

// racers at the back get more of them: game 1's table for four, the same weights beyond. decomp: raceBoxPlaces
static int box_place(World& world, int racers) {
    static constexpr std::uint8_t places[26] = {0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3, 0,
                                                1, 2, 3, 0, 1, 2, 3, 1, 2, 3, 2, 3, 3};
    if (racers <= 4) {
        return places[race_random(world) % 26];
    }
    constexpr int least = 5;
    int total = 0;
    for (int i = 0; i < racers; ++i) {
        total += least + i;
    }
    int at = race_random(world) % total;
    for (int i = 0; i < racers; ++i) {
        at -= least + i;
        if (at < 0) {
            return i;
        }
    }
    return 0;
}

// game 2's: the back of the field more often. decomp2: race2BoxPlaces
static int box_place2(World& world) {
    static constexpr std::uint8_t places[30] = {0, 1, 2, 3, 4, 5, 6, 7, 1, 2, 3, 4, 5, 6, 7,
                                                2, 3, 4, 5, 6, 7, 3, 4, 5, 6, 7, 4, 5, 6, 7};
    return places[race_random(world) % 30];
}

// a box falls on the track ahead of some racer. decomp: race_spawn_box; decomp2: race2_spawn_box
void spawn_box(World& world, const Stage& stage) {
    Race& race = world.race;
    const int racers = count_racers(race);
    if (race.box_steps > 0 || racers == 0 || !race_has_items(world)) {
        return;
    }
    const bool two = race.game == Game::two;
    const int place = two ? box_place2(world) : box_place(world, racers);
    if (place >= racers) {
        return;
    }
    const int owner = race.by_place[static_cast<std::size_t>(place)];
    const Racer& racer = race.racers[owner];
    if (racer.finished) {
        race.box_steps = 10;
        return;
    }
    RaceItem* box = add_race_item(world, RaceItemKind::box, owner);
    if (!box) {
        return;
    }
    const Vec3 vel = world.balls[owner].vel;
    const float speed = square_root(sum_of_squares(vel.x, vel.z));
    float ahead = 85.0f * speed / race.length * 100.0f;
    float step = 0.001f;
    if (racer.wrong_way_steps > 60) {
        ahead = -ahead;
        step = -step;
    }
    const float at = race_wrap(racer.dist + ahead);
    const float width = race_course(race.game, race.track).width;
    Vec3 side = {0, 0, 0};
    side.x = width * (random_part(world) - 0.5f);
    side.z = width * (random_part(world) - 0.5f);
    const Vec3 pos = path_point(stage.race.path, at);
    Vec3 along = path_point(stage.race.path, race_wrap(at + step)) - pos;
    along.y = 0;
    box->vel = with_length(along, 0.19f);
    box->pos = pos + side;
    box->pos.y += 3.5f;
    box->prev_pos = box->pos;
    box->radius = 0.05f;
    box->rot_vel.y = 0x300;
    box->steps_left = 600;

    if (two) {
        race.box_steps = 150;
        return;
    }
    // every racer's hands full: not so soon. The original's 120 for four racers
    int held = 0;
    for (const Racer& other : race.racers) {
        held += static_cast<int>(std::count_if(other.held.begin(), other.held.end(),
                                               [](RacePower p) { return p != RacePower::none; }));
    }
    race.box_steps = static_cast<std::int16_t>((held >= racers * 3 ? 1200 : 480) / std::max(racers, 4));
}

// who a shot fired that way goes for, -1 for nobody
static int find_target(const World& world, int index, Vec3 way) {
    int target = -1;
    float best = -1;
    for (int i = 0; i < max_players; ++i) {
        const Vec3 to = world.balls[i].pos - world.balls[index].pos;
        const float away = length(to);
        if (i == index || world.race.racers[i].out || away > aim_range) {
            continue;
        }
        float score = dot_normalized(way, to);
        if (score < 0) {
            continue;
        }
        score *= 1.0f - away / aim_range;
        if (score > best) {
            best = score;
            target = i;
        }
    }
    return target;
}

// decomp: race_fire_shot
static void fire(World& world, int index, RaceItemKind kind) {
    const Racer& racer = world.race.racers[index];
    const Ball& ball = world.balls[index];
    RaceItem* shot = add_race_item(world, kind, index);
    if (!shot) {
        return;
    }
    race_sound(world, index, 0xE2);
    if (sum_of_squares(ball.vel) > 0) {
        shot->pos = ball.pos + with_length(ball.vel, 2.0f * racer.radius);
        shot->vel = ball.vel + with_length(ball.vel, 0.8f);
    } else {
        const Vec3 ahead = transform_vector(to_mtx(ball.monkey), {-2.0f * racer.radius, 0, 0});
        shot->pos = ball.pos + ahead;
        shot->vel = with_length(ahead, 0.8f);
    }
    shot->prev_pos = shot->pos;
    shot->rot_vel.y = 0x300;
    if (kind != RaceItemKind::ice) {
        shot->rot_vel.x = shot->rot_vel.z = 0x300;
    }
    shot->steps_left = 60;
    shot->own_steps = 180;

    Vec3 way = shot->vel;
    if (!racer.cpu) {
        Mtx m = identity();
        rotate_y(m, world.players[index].camera.rot.y);
        way = transform_vector(m, {0, 0, -1});
        if (dot(way, shot->vel) < 0) {
            return;
        }
    }
    shot->target = static_cast<std::int8_t>(find_target(world, index, way));
}

// decomp: race_drop_item
static void drop(World& world, int index) {
    RaceItem* peel = add_race_item(world, RaceItemKind::peel, index);
    if (!peel) {
        return;
    }
    race_sound(world, index, 0xE2);
    peel->pos = peel->prev_pos = world.balls[index].pos;
    peel->vel = with_length(world.balls[index].vel, 0.8f);
    peel->steps_left = 7200;
    peel->own_steps = 180;
}

// a star or a peel at once, a shot when a human is ahead and near. decomp: race_cpu_use_item
static bool computer_uses(World& world, int index) {
    Race& race = world.race;
    const Racer& racer = race.racers[index];
    const bool ice_track = race.track == 2;
    const std::uint32_t period = ice_track ? 30 : 15;
    const float chance = ice_track ? 0.5f : 0.9f;
    if ((world.tick + static_cast<std::uint32_t>(index) * 8) % period != 0) {
        return false;
    }
    if (racer.held[0] == RacePower::star || racer.held[0] == RacePower::peel) {
        return true;
    }
    for (int i = 0; i < max_players; ++i) {
        Racer& other = race.racers[i];
        if (i == index || other.out || other.cpu || other.finished || other.respawning ||
            other.state == RacerState::fallen || other.hit_by != RacePower::none ||
            other.place > racer.place || other.aim_wait > 0) {
            continue;
        }
        const Vec3 to = world.balls[i].pos - world.balls[index].pos;
        const float away = length(to);
        if (away > aim_range || away < 12 || random_part(world) > chance) {
            continue;
        }
        if (dot_normalized(world.balls[index].vel, to) > cosine(0x3000)) {
            other.aim_wait = 60;
            return true;
        }
    }
    return false;
}

// decomp: race_update_items, race_use_item
void use_item(World& world, int index) {
    Racer& racer = world.race.racers[index];
    if (racer.held[0] == RacePower::none || racer.hit) {
        return;
    }
    const Player& player = world.players[index];
    const bool pressed = (player.input.held & ~player.last_input.held & button_a) != 0;
    if (racer.cpu ? !computer_uses(world, index) : !pressed) {
        return;
    }
    const RacePower used = racer.held[0];
    racer.held = {racer.held[1], racer.held[2], RacePower::none};
    switch (used) {
    case RacePower::none:
        break;
    case RacePower::star:
        race_sound(world, index, 0x52, 5);
        race_sound(world, index, 0xD3);
        racer.mark_steps = 20;
        racer.star_steps = static_cast<std::uint16_t>(std::min(racer.star_steps + 360, 0x7FFF));
        break;
    case RacePower::peel:
        drop(world, index);
        break;
    case RacePower::bomb:
        fire(world, index, RaceItemKind::bomb);
        break;
    case RacePower::ice:
        fire(world, index, RaceItemKind::ice);
        break;
    case RacePower::icosahedron:
        fire(world, index, RaceItemKind::icosahedron);
        break;
    }
}

// decomp: race_shot_home
static void home(const World& world, RaceItem& item) {
    if (item.target < 0) {
        return;
    }
    const Racer& racer = world.race.racers[item.target];
    if (racer.out || racer.hit_by == RacePower::bomb) {
        item.target = -1;
        return;
    }
    const Vec3 to = world.balls[item.target].pos - item.pos;
    const float speed = length(item.vel);
    item.vel = with_length(item.vel + with_length(to, 0.4f), speed);
    if (sum_of_squares(to) < 9) {
        item.target = -1;
    }
}

static void turn(RaceItem& item) {
    item.prev_rot = item.rot;
    item.rot.x = static_cast<Angle>(item.rot.x + item.rot_vel.x);
    item.rot.y = static_cast<Angle>(item.rot.y + item.rot_vel.y);
    item.rot.z = static_cast<Angle>(item.rot.z + item.rot_vel.z);
}

// decomp: race_box_main
static void step_box(World& world, RaceItem& box, float floor) {
    switch (box.state) {
    case RaceItemState::out:
    case RaceItemState::going:
        box.vel.y = static_cast<float>(box.vel.y - 0.009799992);
        box.radius += 0.05f * (0.5f - box.radius);
        break;
    case RaceItemState::taken:
        box.state_steps = 15;
        box.state = RaceItemState::shrinking;
        [[fallthrough]];
    case RaceItemState::shrinking:
        if (box.state_steps > 0) {
            box.state_steps -= 1;
            break;
        }
        box.radius = static_cast<float>(box.radius - 0.03333333333333333);
        if (box.radius < tiny) {
            box.state = RaceItemState::gone;
        }
        break;
    case RaceItemState::gone:
        break;
    }
    box.prev_pos = box.pos;
    box.vel = {static_cast<float>(0.995 * box.vel.x), static_cast<float>(0.995 * box.vel.y),
               static_cast<float>(0.995 * box.vel.z)};
    // decomp2: race2_course_box_main: only up and down, and always there
    if (box.kind == RaceItemKind::course_box) {
        box.vel.x = box.vel.z = 0;
        box.steps_left = 600;
    }
    box.pos = box.pos + box.vel;
    if (box.target >= 0 && !world.race.racers[box.target].out) {
        box.pos.x = world.balls[box.target].pos.x;
        box.pos.z = world.balls[box.target].pos.z;
    }
    turn(box);
    if (box.pos.y - floor >= box.radius) {
        return;
    }
    box.pos.y = floor + box.radius;
    box.vel = box.pos - box.prev_pos;
    if (box.vel.y > 0) {
        box.vel = {static_cast<float>(0.98 * box.vel.x), static_cast<float>(0.98 * box.vel.y),
                   static_cast<float>(0.98 * box.vel.z)};
    } else if (box.vel.y < 0) {
        box.vel.y *= -0.4f;
    }
    if (!box.bounced) {
        box.bounced = 1;
        add_cue(world, CueKind::sound, world.leader, 16 << 11 | 0x132, box.pos);
    }
}

// decomp: race_shot_move, race_dropped_main
static void step_shot(World& world, RaceItem& item, float floor) {
    const bool peel = item.kind == RaceItemKind::peel;
    const float size = peel ? 3 : 1;
    if (item.state == RaceItemState::taken) {
        item.state = RaceItemState::gone;
        return;
    }
    if (item.state == RaceItemState::out && item.steps_left < 5) {
        item.state = RaceItemState::going;
    } else if (item.state == RaceItemState::out) {
        item.radius = std::min(item.radius + (peel ? 0.01f : 0.1f) * size, size);
    } else {
        item.radius *= 1.0f - 1.0f / static_cast<float>(item.steps_left + 1);
    }
    if (peel) {
        item.vel.y = static_cast<float>(item.vel.y - 0.029399976);
    }
    item.prev_pos = item.pos;
    home(world, item);
    const double keep = peel ? 0.9452499881386757 : 0.995;
    item.vel = {static_cast<float>(keep * item.vel.x), static_cast<float>(keep * item.vel.y),
                static_cast<float>(keep * item.vel.z)};
    item.pos = item.pos + item.vel;
    if (item.pos.y - floor < item.radius) {
        item.pos.y = floor + item.radius;
        if (item.vel.y < 0) {
            item.vel.y *= -0.8f;
        }
    }
    turn(item);
}

// decomp2: race2_shot_main, race2_shot_ground, race2_dropped_main
static void step_shot2(World& world, RaceItem& item, const FloorHit& floor) {
    const bool peel = item.kind == RaceItemKind::peel;
    if (item.state == RaceItemState::taken) {
        item.state = RaceItemState::gone;
        return;
    }
    if (item.state == RaceItemState::out && item.steps_left < 5) {
        item.state = RaceItemState::going;
    } else if (item.state == RaceItemState::out) {
        const float size = peel ? 3 : 1;
        item.radius = std::min(item.radius + (peel ? 0.01f : 0.1f) * size, size);
    } else {
        item.radius *= 1.0f - 1.0f / static_cast<float>(item.steps_left + 1);
    }
    item.prev_pos = item.pos;
    const float ground = floor.hit ? floor.pos.y : -100.0f;
    if (peel) {
        item.vel.y = static_cast<float>(item.vel.y - 3.0 * ball_gravity);
        item.vel = item.vel * 0.94525f;
        item.pos = item.pos + item.vel;
        if (item.pos.y - ground < item.radius) {
            item.pos.y = ground + item.radius;
            item.vel.y = item.vel.y < 0 ? item.vel.y * -0.8f : item.vel.y;
        }
        turn(item);
        return;
    }
    home2(world, item);
    const float up = floor.hit ? dot(floor.normal, item.vel) : 0;
    if (up > 0) {
        const float speed = length(item.vel);
        item.vel = with_length(item.vel - floor.normal * (up * 0.1f), speed);
    }
    item.vel.y -= ball_gravity;
    item.vel = item.vel * 0.995f;
    item.pos = item.pos + item.vel;
    if (item.pos.y - ground < 1.2f * item.radius) {
        item.pos.y = ground + 1.2f * item.radius;
    }
    turn(item);
}

// decomp: race_box_collect
static void take_box(World& world, RaceItem& box, int index) {
    Race& race = world.race;
    Racer& racer = race.racers[index];
    if (racer.finished) {
        return;
    }
    const Vec3 vel = world.balls[index].vel;
    box.target = static_cast<std::int8_t>(index);
    box.state = RaceItemState::taken;
    box.vel.y = static_cast<float>(0.1875 * box.radius);
    box.vel = box.vel + vel * 0.25f;
    box.rot_vel.y = static_cast<Angle>(box.rot_vel.y * 4);

    // hands full: the first one goes
    auto slot = std::find(racer.held.begin(), racer.held.end(), RacePower::none);
    if (slot == racer.held.end()) {
        racer.held[0] = racer.held[1];
        racer.held[1] = racer.held[2];
        slot = racer.held.end() - 1;
    }
    // a star, likelier the further behind
    bool catch_up = false;
    if (!racer.wrong_way && racer.place >= 2) {
        float gap = 0;
        for (int i = 0; i < racer.place; ++i) {
            gap += race.racers[race.by_place[i]].total_dist - racer.total_dist;
        }
        gap /= static_cast<float>(racer.place);
        catch_up = random_part(world) < gap / 250.0f;
    }
    static constexpr RacePower given[5] = {RacePower::star, RacePower::ice, RacePower::bomb,
                                           RacePower::icosahedron, RacePower::peel};
    *slot = catch_up ? RacePower::star : given[race_random(world) % 5];
    racer.new_item_steps = 60;
    if (!racer.cpu) {
        race_sound(world, index, 0x39);
        race_sound(world, index, 0x20);
    }
}

// decomp: race_item_hit
static void hit(World& world, RaceItem& item, int index) {
    Racer& racer = world.race.racers[index];
    if (item.owner == index || racer.respawning || racer.finished) {
        return;
    }
    item.state = RaceItemState::taken;
    if (racer.hit_by != RacePower::none) {
        end_hit(racer);
    }
    racer.hit = 1;
    switch (item.kind) {
    case RaceItemKind::bomb:
        racer.hit_by = RacePower::bomb;
        break;
    case RaceItemKind::ice:
        racer.hit_by = RacePower::ice;
        break;
    case RaceItemKind::icosahedron:
        racer.hit_by = RacePower::icosahedron;
        break;
    default:
        racer.hit_by = RacePower::peel;
        break;
    }
}

static void touch(World& world, RaceItem& item) {
    for (int i = 0; i < max_players && item.state == RaceItemState::out; ++i) {
        const Ball& ball = world.balls[i];
        const float radius = world.race.racers[i].radius;
        if (world.race.racers[i].out || !moving_spheres_touch(ball.prev_pos, ball.pos, item.prev_pos, item.pos, radius,
                                  item.radius)) {
            continue;
        }
        const bool box = item.kind == RaceItemKind::box || item.kind == RaceItemKind::course_box;
        if (world.race.game == Game::two && box) {
            take_box2(world, item, i);
        } else if (world.race.game == Game::two) {
            hit_by_item2(world, item, i);
        } else if (box) {
            take_box(world, item, i);
        } else {
            hit(world, item, i);
        }
    }
}

void step_race_items(World& world, const Stage& stage) {
    for (RaceItem& item : world.race.items) {
        if (item.kind == RaceItemKind::none) {
            continue;
        }
        item.steps_left -= 1;
        if (item.steps_left <= 0 || item.state == RaceItemState::gone) {
            item = {};
            continue;
        }
        Vec3 over = item.pos;
        over.y += 0.5f;
        const FloorHit found = find_floor(world, stage, over);
        const float floor = found.hit ? found.pos.y : -100.0f;
        if (item.kind == RaceItemKind::box || item.kind == RaceItemKind::course_box) {
            step_box(world, item, floor);
        } else if (world.race.game == Game::two) {
            step_shot2(world, item, found);
        } else {
            step_shot(world, item, floor);
        }
        if (item.home_wait > 0) {
            item.home_wait -= 1;
        }
        if (item.own_steps > 0) {
            item.own_steps -= 1;
            if (item.own_steps == 0) {
                item.owner = -1;
            }
        }
        touch(world, item);
    }
}
