// Monkey Dogfight's guns, missiles and items: the sight and its locks, the missile warning, the
// shots' flight and hits, and the bananas and missile packs the arena holds.
// decomp2: dogfight_missile.c, item_dogfight.c
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/dogfight.hpp"
#include "world/step.hpp"
#include "world/world.hpp"

#include <algorithm>

static constexpr Vec3 muzzle = {0, -0.5f, -0.9f};
static constexpr int most_missiles = 20;
static constexpr int item_back_steps = 20 * 60;

// what is in the sight: the plane nearest its middle, those in its box and how long; the locks.
// The original measures on the screen; this measures in the plane's own space from the camera's
// place behind it. decomp2: dogfight_lock_on
static void lock_on(World& world, int index) {
    Pilot& pilot = world.dogfight.pilots[index];
    const Ball& ball = world.balls[index];
    pilot.close = 0;
    pilot.full_lock = pilot.locked = pilot.aiming = 0;
    pilot.sight = -1;
    const bool play = world.dogfight.phase == DogfightPhase::play;
    if (!play || pilot.down) {
        pilot.lock_steps = {};
        return;
    }
    const Vec3 forward = transform_vector(ball.transform, {0, 0, -1});
    float best_dot = 0;
    for (int i = 0; i < max_players; ++i) {
        const Pilot& other = world.dogfight.pilots[i];
        if (i == index || !other.in || other.safe || other.out || other.down_steps > 180) {
            continue;
        }
        Vec3 way = world.balls[i].pos - ball.pos;
        normalize(way);
        const float facing = dot(forward, way);
        Vec3 seen = inverse_point(ball.transform, world.balls[i].pos);
        seen.y -= 0.6f;
        seen.z -= 3.1f;
        if (facing <= 0.707f || seen.z >= -0.1f) {
            continue;
        }
        const float x = seen.x / -seen.z, y = seen.y / -seen.z;
        if (facing > best_dot) {
            best_dot = facing;
            pilot.sight = static_cast<std::int8_t>(i);
        }
        if (x > -0.23f && x < 0.23f && y > -0.18f && y < 0.28f) {
            pilot.aiming |= static_cast<std::uint8_t>(1 << i);
        }
    }
    if (pilot.sight >= 0 && distance(world.balls[pilot.sight].pos, ball.pos) < 220) {
        pilot.close = 1;
    }
    for (int i = 0; i < max_players; ++i) {
        if (i == index) {
            continue;
        }
        const bool aimed = (pilot.aiming >> i & 1) != 0;
        const int was = pilot.lock_steps[i];
        pilot.lock_steps[i] = static_cast<std::int16_t>(aimed ? std::min(was + 1, 600) : 0);
        if (pilot.lock_steps[i] >= 36) {
            pilot.locked |= static_cast<std::uint8_t>(1 << i);
            if (was < 36) {
                add_dogfight_cue(world, DogfightCue::lock, index, ball.pos);
            }
            if (pilot.lock_steps[i] >= 120) {
                pilot.full_lock |= static_cast<std::uint8_t>(1 << i);
            }
        }
    }
    // planes no longer locked leave the list; the newly locked join its end
    std::array<std::int8_t, 3> kept = {-1, -1, -1};
    int count = 0;
    for (const std::int8_t lock : pilot.locks) {
        if (lock >= 0 && (pilot.locked >> lock & 1) && count < 3) {
            kept[count++] = lock;
        }
    }
    for (int i = 0; i < max_players && count < 3; ++i) {
        if ((pilot.locked >> i & 1) && std::find(kept.begin(), kept.end(), i) == kept.end()) {
            kept[count++] = static_cast<std::int8_t>(i);
        }
    }
    pilot.locks = kept;
}

// who has it locked, whose missiles chase it. decomp2: dogfight_missile_warning
static void missile_warning(World& world, int index) {
    Pilot& pilot = world.dogfight.pilots[index];
    pilot.locked_by = pilot.chased_by = 0;
    std::int8_t last = -1;
    for (int i = 0; i < max_players; ++i) {
        const Pilot& other = world.dogfight.pilots[i];
        if (i != index && other.in && (other.locked >> index & 1)) {
            pilot.locked_by |= static_cast<std::uint8_t>(1 << i);
        }
    }
    for (int i = 0; i < max_dogfight_shots; ++i) {
        const DogfightShot& shot = world.dogfight.shots[i];
        if (shot.used && !shot.bullet && !shot.stopped && shot.target == index) {
            pilot.chased_by |= static_cast<std::uint8_t>(1 << shot.owner);
            last = static_cast<std::int8_t>(i);
        }
    }
    if (pilot.chased_by == 0) {
        pilot.homed_steps = 0;
    } else if (++pilot.homed_steps > 60 && pilot.last_chaser != last) {
        pilot.homed_steps = 0;
    }
    pilot.last_chaser = last;
}

static int count_shots(const World& world, bool bullets) {
    int count = 0;
    for (const DogfightShot& shot : world.dogfight.shots) {
        count += shot.used && shot.bullet == bullets;
    }
    return count;
}

static DogfightShot* free_shot(World& world) {
    for (DogfightShot& shot : world.dogfight.shots) {
        if (!shot.used) {
            shot = {};
            shot.used = 1;
            shot.power = 1;
            shot.radius = 0.05f;
            return &shot;
        }
    }
    return nullptr;
}

// decomp2: dogfight_fire_missile
static void fire_missile(World& world, int index) {
    Pilot& pilot = world.dogfight.pilots[index];
    const Ball& ball = world.balls[index];
    DogfightShot* shot = count_shots(world, false) < 30 ? free_shot(world) : nullptr;
    if (!shot) {
        return;
    }
    pilot.missile_wait = 20;
    pilot.missiles -= 1;
    shot->owner = static_cast<std::int8_t>(index);
    shot->pos = transform_point(ball.transform, muzzle);
    shot->prev_pos = ball.pos;
    Vec3 forward = transform_vector(ball.transform, {0, 0, -1});
    shot->turn = identity();
    rotate_y(shot->turn, arc_tangent(-forward.x, -forward.z));
    rotate_x(shot->turn, arc_tangent(forward.y, square_root(sum_of_squares(forward.x, forward.z))));
    shot->vel = ball.vel + forward * 0.046296295f;
    shot->target = pilot.locks[0];
    if (shot->target >= 0) {
        if (pilot.full_lock >> shot->target & 1) {
            shot->full_lock = 1;
            shot->power = 3;
        }
        pilot.lock_steps[shot->target] = -1;
    }
    add_dogfight_cue(world, DogfightCue::missile, index, ball.pos);
}

// decomp2: dogfight_fire_bullet
static void fire_bullet(World& world, int index) {
    Pilot& pilot = world.dogfight.pilots[index];
    const Ball& ball = world.balls[index];
    DogfightShot* shot = count_shots(world, true) < 30 ? free_shot(world) : nullptr;
    if (!shot) {
        return;
    }
    pilot.gun_wait = 7;
    shot->bullet = 1;
    shot->owner = static_cast<std::int8_t>(index);
    shot->pos = transform_point(ball.transform, muzzle);
    shot->prev_pos = ball.pos;
    shot->turn = ball.transform;
    shot->turn.m[0][3] = shot->turn.m[1][3] = shot->turn.m[2][3] = 0;
    shot->vel = ball.vel + transform_vector(ball.transform, {0, 0, -5.5555553f});
    // a little spread
    Mtx spin = ball.transform;
    rotate_z(spin, to_angle(65535.0f * random_part(world)));
    shot->vel = shot->vel + transform_vector(spin, {0.09f * random_part(world), 0, 0});
    shot->target = -1;
    shot->full_lock = pilot.close; // carries further at a plane in range
}

// decomp2: dogfight_ball_weapons
void step_weapons(World& world, int index) {
    Pilot& pilot = world.dogfight.pilots[index];
    const bool armed = pilot.flying && world.dogfight.phase == DogfightPhase::play;
    const bool fire = armed && pilot.fire;
    const bool launch = armed && pilot.launch;
    if (pilot.missile_wait > 0) {
        pilot.missile_wait -= 1;
    }
    if (pilot.gun_wait > 0) {
        pilot.gun_wait -= 1;
    }
    lock_on(world, index);
    missile_warning(world, index);
    if (pilot.down) {
        return;
    }
    if (launch && pilot.missiles == 0 && !pilot.computer) {
        add_dogfight_cue(world, DogfightCue::empty, index, world.balls[index].pos);
    } else if (launch && pilot.missile_wait == 0) {
        if (pilot.computer) {
            pilot.missiles = most_missiles;
        }
        fire_missile(world, index);
    }
    if (fire && pilot.gun_heat < 120) {
        if (pilot.gun_heat == 0) {
            add_dogfight_cue(world, DogfightCue::gun, index, world.balls[index].pos);
        }
        pilot.gun_heat += 1;
        if (pilot.gun_wait == 0) {
            fire_bullet(world, index);
        }
    } else if (pilot.gun_heat > 0) {
        if (fire || pilot.gun_heat == 120) {
            add_dogfight_cue(world, DogfightCue::gun_off, index, world.balls[index].pos);
        }
        pilot.gun_heat = static_cast<std::int16_t>(fire ? pilot.gun_heat : std::max(pilot.gun_heat - 10, 0));
    }
}

// decomp2: dogfight_missile_steer
static void steer(World& world, DogfightShot& shot) {
    const Vec3 forward = transform_vector(shot.turn, {0, 0, -1});
    float top = 2.3148148f;
    float dist = 0;
    if (shot.target >= 0) {
        dist = distance(world.balls[shot.target].pos, shot.pos);
        top = std::clamp(0.037037037f * dist, 1.6203704f, 4.6296296f);
    }
    top *= shot.power;
    float speed = length(shot.vel);
    if (speed < top) {
        shot.vel = shot.vel + forward * (0.6944444f * shot.power / 60.0f);
    } else if (speed > top) {
        shot.vel = with_length(shot.vel, top);
    }
    speed = length(shot.vel);
    if (shot.target < 0) {
        return;
    }
    const Ball& ball = world.balls[shot.target];
    const Pilot& pilot = world.dogfight.pilots[shot.target];
    bool lost = !pilot.in || pilot.safe;
    float turn = shot.age < 36 ? shot.age / 36.0f : 1.0f;
    if (pilot.down) {
        turn *= 0.75f;
    }
    Vec3 way = ball.pos - shot.pos;
    normalize(way);
    if (dot(forward, way) < 0.707f) {
        lost |= shot.off_cone > 18;
        shot.off_cone += 1;
    } else {
        shot.off_cone = 0;
    }
    if (lost) {
        shot.target = -1;
        return;
    }
    if (shot.off_cone > 0) {
        return;
    }
    // lead the target
    const Vec3 mid = (ball.pos + shot.aim) * 0.5f - shot.pos;
    float ahead = length(mid) / std::max(speed, 0.46296296f) * 0.95f;
    float most = 48;
    if (shot.full_lock) {
        most *= 0.5f;
        ahead *= 0.5f;
        turn *= 3.3f;
    }
    shot.aim = ball.pos + ball.vel * std::min(ahead, most);
    Vec3 to_aim = shot.aim - shot.pos;
    normalize(to_aim);
    Vec3 axis = cross(forward, to_aim);
    float sine_of = normalize(axis);
    if (!shot.full_lock) {
        sine_of = std::min(sine_of, 0.22f);
    }
    const Quat q = quat_from_axis(inverse_vector(shot.turn, axis), to_angle(992.0f * (shot.power * (sine_of * turn))));
    const Mtx turned = multiply(shot.turn, to_mtx(q));
    shot.turn = turned;
    shot.vel = transform_vector(shot.turn, {0, 0, -1}) * speed;
}

// the stage stops it; a plane it sweeps through takes 5 (bullet) or 25 (missile), the shooter 10
// points a health; the last hit downs it for 1000. decomp2: dogfight_missile_collide
static void collide_shot(World& world, const Stage& stage, DogfightShot& shot) {
    BallBody body = {};
    body.pos = shot.pos;
    body.prev_pos = shot.prev_pos;
    body.vel = shot.vel;
    body.radius = shot.radius;
    body.friction = 0.01f;
    body.game = Game::two;
    collide_stage(world, stage, body);
    if (body.touched) {
        shot.stopped = 1;
        add_dogfight_cue(world, DogfightCue::blast, shot.owner, shot.prev_pos,
                         shot.bullet ? 0 : 1 | (shot.target >= 0 ? 4 : 0));
        return;
    }
    for (int i = 0; i < max_players; ++i) {
        Pilot& pilot = world.dogfight.pilots[i];
        const Ball& ball = world.balls[i];
        if (!pilot.in || i == shot.owner || pilot.safe || pilot.out ||
            sum_of_squares(ball.pos - shot.pos) > 36.0f ||
            !moving_spheres_touch(ball.prev_pos, ball.pos, shot.prev_pos, shot.pos, dogfight_radius, shot.radius)) {
            continue;
        }
        const int damage = shot.bullet ? 5 : 25;
        if (!pilot.spent) {
            pilot.health = static_cast<std::int16_t>(pilot.health - damage);
            give_points(world, shot.owner, damage * 10, 30);
        }
        if (pilot.health <= 0) {
            if (!pilot.down) {
                give_points(world, shot.owner, 1000, 60);
                world.dogfight.pilots[shot.owner].popup = 1000 + damage * 10;
                pilot.down = 1;
                pilot.shot_by = shot.owner;
                world.dogfight.pilots[shot.owner].hit_steps = 1;
                world.dogfight.pilots[shot.owner].hit_note = static_cast<std::uint8_t>(i | 8);
                add_dogfight_cue(world, DogfightCue::shot_down, i, ball.pos, shot.owner);
            }
            pilot.tumble = 0.15f;
        }
        const Pilot& owner = world.dogfight.pilots[shot.owner];
        if (!shot.bullet && !pilot.spent && !(owner.hit_note >= 8 && owner.hit_steps > 0 && owner.hit_steps <= 120)) {
            world.dogfight.pilots[shot.owner].hit_steps = 1;
            world.dogfight.pilots[shot.owner].hit_note = static_cast<std::uint8_t>(i);
        }
        add_dogfight_cue(world, shot.bullet ? DogfightCue::hit : DogfightCue::blast, i, ball.pos,
                         shot.bullet ? shot.owner : 2 | shot.owner << 3);
        shot.stopped = 1;
        if (shot.bullet) {
            shot.used = 0;
        }
        return;
    }
}

// decomp2: dogfight_missile_main, dogfight_bullet_main
void step_shots(World& world, const Stage& stage) {
    const int missiles = count_shots(world, false), bullets = count_shots(world, true);
    for (DogfightShot& shot : world.dogfight.shots) {
        if (!shot.used) {
            continue;
        }
        shot.age += 1;
        shot.prev_pos = shot.pos;
        if (shot.bullet) {
            const int life = std::max(78 - bullets * 3 / 2, 30);
            if ((!shot.full_lock && shot.age > life) || shot.age > 78) {
                shot.used = 0;
                continue;
            }
            shot.pos = shot.pos + shot.vel;
            shot.radius = std::min(shot.radius + 1.1f / 30.0f, 1.1f);
            collide_shot(world, stage, shot);
            continue;
        }
        const int life = std::max(420 - missiles * 9, 120);
        if ((shot.target < 0 && shot.age > life) || shot.age > 420) {
            shot.stopped = 1;
        }
        if (shot.stopped) {
            // the trail fades
            if (++shot.stop_steps > 80) {
                shot.used = 0;
            }
            continue;
        }
        steer(world, shot);
        shot.pos = shot.pos + shot.vel;
        shot.radius = std::min(shot.radius + 0.75f / 30.0f, 0.75f);
        collide_shot(world, stage, shot);
    }
}

// decomp2: dogfightItems98, 99, 9A: missile packs round the middle, bananas out along the axes
void place_dogfight_items(World& world) {
    Dogfight& fight = world.dogfight;
    fight.items = {};
    int count = 0;
    static constexpr float heights[dogfight_stages] = {136, 500, 600};
    static constexpr float row_heights[dogfight_stages] = {120, 430, 530};
    static constexpr float row_out[dogfight_stages] = {700, 200, 200};
    const int stage = fight.stage % dogfight_stages;
    for (int i = 0; i < 8; ++i) {
        Mtx turn = identity();
        rotate_y(turn, static_cast<Angle>(0x2000 * i + 0x6000));
        Vec3 pos = transform_vector(turn, {0, 0, 51.30004f});
        pos.y = heights[stage];
        fight.items[count++] = {pos, 0, DogfightItemKind::missiles, 1};
    }
    if (stage != 1) {
        fight.items[count++] = {{0, stage == 0 ? 150.0f : 600.0f, 0}, 0, DogfightItemKind::bunch, 1};
    }
    const int rows = stage == 0 ? 4 : 2;
    for (int row = 0; row < rows; ++row) {
        for (int j = -3; j <= 3; ++j) {
            const float along = 20.0f * j, out = row % 2 == 0 ? row_out[stage] : -row_out[stage];
            const Vec3 pos = row < 2 ? Vec3{out, row_heights[stage], along} : Vec3{along, row_heights[stage], out};
            fight.items[count++] = {pos, 0, DogfightItemKind::bunch, 1};
        }
    }
    fight.item_count = static_cast<std::uint8_t>(count);
}

// taken by touching; back after 20 seconds. decomp2: item_dogfight_coli
void step_dogfight_items(World& world) {
    Dogfight& fight = world.dogfight;
    for (int n = 0; n < fight.item_count; ++n) {
        DogfightItem& item = fight.items[n];
        if (!item.there) {
            if (--item.gone_steps == 0) {
                item.there = 1;
            }
            continue;
        }
        const float radius = item.kind == DogfightItemKind::missiles ? 8.0f : 6.5f;
        for (int i = 0; i < max_players; ++i) {
            Pilot& pilot = fight.pilots[i];
            const Ball& ball = world.balls[i];
            if (!pilot.in || pilot.out || pilot.in_sea ||
                !moving_spheres_touch(ball.prev_pos, ball.pos, item.pos, item.pos, dogfight_radius, radius)) {
                continue;
            }
            item.there = 0;
            item.gone_steps = item_back_steps;
            if (item.kind == DogfightItemKind::missiles) {
                pilot.missiles = static_cast<std::uint8_t>(std::min(pilot.missiles + 5, most_missiles));
            } else {
                if (!pilot.down) {
                    const int most = world.dogfight_rules.survival ? 2 * dogfight_health : dogfight_health;
                    pilot.health = static_cast<std::int16_t>(std::min(pilot.health + 15, most));
                }
                give_points(world, i, 10, 30);
            }
            add_dogfight_cue(world, DogfightCue::item, i, item.pos, static_cast<int>(item.kind));
            break;
        }
    }
}
