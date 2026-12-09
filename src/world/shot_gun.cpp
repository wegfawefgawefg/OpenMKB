// Monkey Shot's players: the sights, the gun, the shots in flight, the items and the lives.
// decomp2: shooting_mode.c (sh_move_site, sh_push_sites, sh_lock_on, sh_fire_input, sh_reload_input),
// shooting_gun.c, shooting_item.c
#include "math/trig.hpp"
#include "world/step.hpp"
#include "world/world.hpp"

#include <algorithm>

static constexpr int fps = 60;
static constexpr int site_radius = 20; // the sights push each other apart (sh_push_sites)
static constexpr int lock_reach = 40;  // sh_lock_on: the nearest target within 40 pixels
static constexpr int item_time = 20 * fps;
// decomp2: shWeapons[0], the only one used: 6 bullets, 5 frames between shots, 48 to reload, speed 10
static constexpr int fire_wait = 5;
static constexpr int reload_time = 48;
static constexpr float shot_speed = 10;
static constexpr float pixel_at_70 = 70.0f / shot_focal;

int shot_random(World& world) {
    world.random.state = world.random.state * 0x41C64E6Du + 0x3039u;
    return static_cast<int>((world.random.state >> 16) & 0x7FFF);
}

float shot_random01(World& world) {
    return static_cast<float>(shot_random(world)) / 32767.0f;
}

// decomp2: sh_state_shoot's first frame: one in the middle, two side by side, four in the corners; ours past 4
void place_sight(MonkeyShot& shot, int player, int count) {
    Gunner& gunner = shot.gunners[static_cast<std::size_t>(player)];
    if (count <= 1) {
        gunner.site_x = gunner.site_y = 0;
    } else if (count == 2) {
        gunner.site_x = static_cast<std::int16_t>(player % 2 == 0 ? -160 : 160);
        gunner.site_y = 0;
    } else {
        gunner.site_x = static_cast<std::int16_t>(player % 2 == 0 ? -160 : 160);
        gunner.site_y = static_cast<std::int16_t>((player / 2) % 2 == 0 ? 120 : -120);
        if (count > 4) {
            gunner.site_x = static_cast<std::int16_t>(-240 + 160 * (player % 4));
            gunner.site_y = static_cast<std::int16_t>(player < 4 ? 120 : -120);
        }
    }
}

// decomp2: sh_player_hit: a life goes a second later, and hits in that second are free
void hurt_gunner(World& world, int player) {
    Gunner& gunner = world.shot.gunners[static_cast<std::size_t>(player % max_players)];
    if (gunner.hurt_steps != 0 || !gunner.in) {
        return;
    }
    gunner.hurt_steps = fps;
    gunner.combo = 0;
    add_cue(world, CueKind::shot, player, shot_cue_hurt, {});
}

bool shot_capture_unhurt = false;

// decomp2: sh_players_damage
static void take_life(Gunner& gunner) {
    if (gunner.hurt_steps == 0 || --gunner.hurt_steps > 0 || shot_capture_unhurt) {
        return;
    }
    gunner.lives = gunner.lives > 0 ? static_cast<std::uint8_t>(gunner.lives - 1) : 0;
    gunner.combo = 0;
    if (gunner.lives == 0) {
        gunner.bullets = 0;
        gunner.spare = 0;
    }
}

// decomp2: sh_lock_on: the target nearest the sight on the screen, within 40 pixels and its size
static int lock_on(const MonkeyShot& shot, const Gunner& gunner) {
    const float sx = 320.0f + gunner.site_x, sy = 240.0f - gunner.site_y;
    int best = -1;
    float best_far = static_cast<float>(lock_reach * lock_reach);
    for (int i = 0; i < max_shot_targets; ++i) {
        const ShotTarget& target = shot.targets[static_cast<std::size_t>(i)];
        float x, y;
        const Vec3 cam = shot_to_camera(shot, target.pos);
        if (target.kind == 0xFF || target.state == shot_dying || target.state == shot_start ||
            target.state == shot_end || (target.flags & 2) || !shot_on_screen(cam, x, y)) {
            continue;
        }
        const float reach = target.radius / -cam.z * shot_focal * gunner.sight_size + 8;
        const float far = (x - sx) * (x - sx) + (y - sy) * (y - sy);
        if (far < best_far && far < reach * reach) {
            best_far = far;
            best = i;
        }
    }
    return best;
}

// decomp2: sh_move_site: stick / 8, faster the longer it is held; the wide sight 1.2 times as fast. The
// mouse puts the sight where it points
static void move_sight(Gunner& gunner, const PadInput& input) {
    if (input.held & button_aim) {
        gunner.site_x = static_cast<std::int16_t>(std::clamp<int>(input.aim_x, -320, 320));
        gunner.site_y = static_cast<std::int16_t>(std::clamp<int>(input.aim_y, -240, 240));
        gunner.held_steps = 0;
        return;
    }
    const bool pushed = input.stick_x * input.stick_x + input.stick_y * input.stick_y > 8 * 8;
    gunner.held_steps = pushed ? static_cast<std::uint8_t>(std::min(gunner.held_steps + 1, 40)) : 0;
    const float held = static_cast<float>(gunner.held_steps) / 40;
    float speed = (1 + 0.7f * held * held * held * held) / 8 * 2.4f; // the stick is ours, -60 to 60
    if (gunner.wide_steps > 0) {
        speed *= 1.2f;
    }
    gunner.site_x = static_cast<std::int16_t>(std::clamp(gunner.site_x + to_int(input.stick_x * speed), -300, 300));
    gunner.site_y = static_cast<std::int16_t>(std::clamp(gunner.site_y + to_int(input.stick_y * speed), -220, 220));
}

// decomp2: sh_push_sites: sights are discs that push each other apart
static void push_sights(MonkeyShot& shot) {
    for (int i = 0; i < max_players; ++i) {
        for (int j = i + 1; j < max_players; ++j) {
            Gunner& a = shot.gunners[static_cast<std::size_t>(i)];
            Gunner& b = shot.gunners[static_cast<std::size_t>(j)];
            if (!a.in || !b.in || a.lives == 0 || b.lives == 0 || a.gun == 5 || b.gun == 5) {
                continue;
            }
            const int dx = b.site_x - a.site_x, dy = b.site_y - a.site_y;
            if (dx * dx + dy * dy >= 4 * site_radius * site_radius) {
                continue;
            }
            const int push_x = dx == 0 && dy == 0 ? 1 : (dx > 0) - (dx < 0);
            const int push_y = (dy > 0) - (dy < 0);
            a.site_x = static_cast<std::int16_t>(a.site_x - push_x);
            a.site_y = static_cast<std::int16_t>(a.site_y - push_y);
            b.site_x = static_cast<std::int16_t>(b.site_x + push_x);
            b.site_y = static_cast<std::int16_t>(b.site_y + push_y);
        }
    }
}

// decomp2: sh_shot_create: from below the eye to the target under the sight, or straight on, in 3 to 5 frames
static void fire(World& world, Gunner& gunner) {
    MonkeyShot& shot = world.shot;
    ShotShot* slot = nullptr;
    for (ShotShot& flying : gunner.flying) {
        if (flying.life <= 0) {
            slot = &flying;
            break;
        }
    }
    if (!slot) {
        return;
    }
    ShotShot& flying = *slot;
    flying = {};
    const float per_pixel = 0.2f / shot_focal;
    Vec3 aim = {per_pixel * gunner.site_x, per_pixel * gunner.site_y, -0.2f};
    normalize(aim);
    aim = aim * shot_speed;
    float frames = 10;
    Vec3 to = aim * frames; // in the camera's space, from the eye
    const ShotTarget* target =
        gunner.lock >= 0 ? &shot.targets[static_cast<std::size_t>(gunner.lock)] : nullptr;
    if (target && target->kind == 0xFF) {
        target = nullptr;
    }
    // the boss: the weak point under the sight (decomp2: player->target = lbl_15_bss_1ED30)
    const BossAim& boss_aim = shot.boss_aims[static_cast<std::size_t>(&gunner - shot.gunners.data())];
    const bool at_boss = shot.phase == ShotPhase::boss && boss_aim.coli != boss_coli_none;
    if (target) {
        to = shot_to_camera(shot, target->pos);
        frames = length(to) / shot_speed;
    } else if (at_boss) {
        to = shot_to_camera(shot, boss_aim.pos);
        frames = length(to) / shot_speed;
    }
    Vec3 start = {0, frames > 10 ? -4.0f : -4.0f * frames / 10, 0};
    if (frames < 3) {
        flying.vel = (to - start) * (1.0f / 3);
        frames = 3;
    } else if (frames > 5) {
        flying.vel = (to - start) * (1.0f / 10);
        frames = 5;
    } else {
        flying.vel = (to - start) * (1.0f / frames);
    }
    flying.start = start;
    flying.aim_steps = static_cast<std::int16_t>(to_int(frames));
    flying.size = gunner.sight_size;
    flying.life = fps;
    flying.pos = flying.prev_pos = shot_to_world(shot, start);
    flying.target = -1;
    flying.coli = boss_coli_none;
    if (at_boss) {
        // decomp2: sh_shot_create's boss half: it hits if the sight is on the sphere
        const Vec3 cam = shot_to_camera(shot, boss_aim.pos);
        float x, y;
        if (shot_on_screen(cam, x, y)) {
            const float size = boss_aim.radius / (length(cam) * 0.57735f);
            const float dx = x - 320 - gunner.site_x, dy = 240 - y - gunner.site_y;
            if (240 * size > square_root(dx * dx + dy * dy)) {
                flying.coli = boss_aim.coli;
            }
        }
    }
    if (target) {
        // aimed: it hits when it gets there, if the sight is on the target's sphere
        const Vec3 cam = shot_to_camera(shot, target->pos);
        float x, y;
        if (shot_on_screen(cam, x, y)) {
            const float size = target->radius / 2 / (length(cam) * 0.57735f);
            const float dx = x - 320 - gunner.site_x, dy = 240 - y - gunner.site_y;
            if (240 * size > square_root(dx * dx + dy * dy)) {
                flying.target = gunner.lock;
            }
        }
    }
}

// decomp2: sh_shots_move, sh_shots_remove
static void move_shots(MonkeyShot& shot, Gunner& gunner) {
    for (ShotShot& flying : gunner.flying) {
        if (flying.life == -999) {
            flying.life = 0; // it hit
            continue;
        }
        if (flying.life <= 0) {
            continue;
        }
        if (flying.target >= 0) {
            flying.aim_steps -= 1;
        }
        const float age = static_cast<float>(fps - flying.life);
        flying.pos = shot_to_world(shot, flying.start + flying.vel * (age + 1));
        flying.prev_pos = shot_to_world(shot, flying.start + flying.vel * age);
        flying.life -= 1;
        if (flying.life <= 0) {
            gunner.combo = 0; // missed
        }
    }
}

// decomp2: sh_gun_main's states, sh_fire_input, sh_reload_input
static void step_gun(World& world, int player) {
    MonkeyShot& shot = world.shot;
    Gunner& gunner = shot.gunners[static_cast<std::size_t>(player)];
    const Player& who = world.players[static_cast<std::size_t>(player)];
    const std::uint16_t pressed = who.input.held & ~who.last_input.held;
    const bool wants_fire = (pressed & (button_a | button_r)) != 0;
    const bool wants_reload = (pressed & (button_b | button_l)) != 0;
    if (gunner.lives == 0) {
        gunner.gun = 2;
        gunner.bullets = 0;
        gunner.spare = 0;
    } else if (gunner.bullets + gunner.spare == 0 && gunner.gun != 5) {
        gunner.gun = 5;
        gunner.charge = shot_charge;
        gunner.charge_bar = shot_charge * 100;
    }
    // reloading: B or L
    if (gunner.bullets < shot_gun_size && gunner.spare > 0 && gunner.lives > 0 && wants_reload) {
        gunner.reload_rate = std::max<std::int16_t>(gunner.reload_rate, 400);
        if (gunner.gun == 0) {
            gunner.reload_steps = reload_time * 100;
            gunner.reload_rate = static_cast<std::int16_t>(gunner.bullets > 3   ? 475
                                                           : gunner.bullets > 2 ? 450
                                                           : gunner.bullets > 1 ? 425
                                                                                : 400);
            gunner.gun = 4;
            gunner.big_gun = 0;
            add_cue(world, CueKind::shot, player, shot_cue_reload, {});
        }
    }
    switch (gunner.gun) {
    case 0:
        if (wants_fire && gunner.bullets > 0) {
            gunner.bullets -= 1;
            gunner.shots = static_cast<std::uint16_t>(std::min(gunner.shots + 1, 60000));
            gunner.reload_steps = fire_wait * 100;
            gunner.gun = 1;
            fire(world, gunner);
            add_cue(world, CueKind::shot, player, shot_cue_fire, {});
            if (gunner.bullets == 0 && world.shot_rules.auto_reload == 0) {
                add_cue(world, CueKind::shot, player, shot_cue_empty, {});
            }
        }
        if (gunner.bullets == 0 && gunner.spare > 0 && world.shot_rules.auto_reload) {
            gunner.reload_steps = reload_time * 100;
            gunner.reload_rate = 100;
            gunner.gun = 4;
            gunner.big_gun = 0;
            add_cue(world, CueKind::shot, player, shot_cue_reload, {});
        }
        break;
    case 1:
        if (gunner.reload_steps > 0) {
            gunner.reload_steps = static_cast<std::int16_t>(std::max(gunner.reload_steps - 100, 0));
        } else {
            gunner.gun = 0;
        }
        break;
    case 4:
        if (gunner.reload_steps > 0) {
            gunner.reload_steps = static_cast<std::int16_t>(std::max(gunner.reload_steps - gunner.reload_rate, 0));
            const int loaded = shot_gun_size * (reload_time * 100 - gunner.reload_steps) / (reload_time * 100);
            if (loaded > gunner.bullets && gunner.spare > 0) {
                gunner.bullets = static_cast<std::uint8_t>(loaded);
                gunner.spare -= 1;
                if (loaded % 2 == 1) {
                    add_cue(world, CueKind::shot, player, shot_cue_load, {});
                }
            }
        } else {
            gunner.gun = 0;
            gunner.reload_rate = 0;
            gunner.lock = -1;
            gunner.lock_steps = 0;
        }
        break;
    case 5:
        // decomp2: sh_gun_no_bullet: hammer A; the bar fills back by itself
        if (world.tick % 10 == 0) {
            gunner.charge = static_cast<std::int16_t>(std::min(gunner.charge + 1, shot_charge));
        }
        if (gunner.charge_bar > gunner.charge * 100) {
            gunner.charge_bar = static_cast<std::int16_t>(gunner.charge_bar - 30);
        } else {
            gunner.charge_bar = static_cast<std::int16_t>(std::min(gunner.charge_bar + 17, shot_charge * 100));
        }
        if (pressed & button_a) {
            gunner.charge = static_cast<std::int16_t>(gunner.charge - 3);
            add_cue(world, CueKind::shot, player, shot_cue_load, {});
        }
        if (gunner.charge <= 0 && gunner.charge_bar <= 0) {
            gunner.gun = 0;
            gunner.spare = 50;
            int count = 0;
            for (const Gunner& other : shot.gunners) {
                count += other.in;
            }
            place_sight(shot, player, count);
        }
        break;
    default:
        break;
    }
    move_shots(shot, gunner);
}

// decomp2: sh_items_player_main: the wide sight's size, the double score's time
static void step_powers(Gunner& gunner) {
    if (gunner.wide_steps <= 0) {
        gunner.sight_size = 1;
    } else {
        gunner.sight_size = 2;
        if (gunner.wide_steps < fps) {
            gunner.sight_size = 1 + static_cast<float>(gunner.wide_steps) / fps;
        } else if (gunner.wide_steps > item_time - fps) {
            gunner.sight_size = 2 - static_cast<float>(fps + gunner.wide_steps - item_time) / fps;
        }
        gunner.wide_steps -= 1;
    }
    if (gunner.double_steps > 0) {
        gunner.double_steps -= 1;
    }
}

// decomp2: sh_items_get: an item under the sight (30 pixels, 60 wide) is taken; no shot needed
static void take_items(World& world, int player) {
    MonkeyShot& shot = world.shot;
    Gunner& gunner = shot.gunners[static_cast<std::size_t>(player)];
    for (ShotItem& item : shot.items) {
        if (item.kind == 0 || item.timer > 9 * fps || item.get_steps != 0) {
            continue;
        }
        float x, y;
        if (!shot_on_screen(shot_to_camera(shot, item.pos), x, y)) {
            continue;
        }
        const float dx = x - 320 - gunner.site_x, dy = 240 - y - gunner.site_y;
        const float reach = gunner.wide_steps > 0 ? 60.0f : 30.0f;
        if (dx * dx + dy * dy >= reach * reach) {
            continue;
        }
        item.player = static_cast<std::uint8_t>(player);
        item.get_steps = fps;
        add_cue(world, CueKind::shot, player, shot_cue_item, item.pos);
        switch (item.kind - 1) {
        case 1:
            gunner.double_steps = static_cast<std::int16_t>(std::min(gunner.double_steps + item_time, 30000));
            break;
        case 2:
            gunner.bullets = 18;
            gunner.big_gun = 1;
            break;
        case 3:
            shot.stop_steps = 5 * fps;
            shot.stopper = static_cast<std::uint8_t>(player);
            item.get_steps = item.timer = 6 * fps;
            break;
        case 4:
            gunner.spare = static_cast<std::uint16_t>(std::min(gunner.spare + 30, 999));
            break;
        case 6:
            gunner.lives = static_cast<std::uint8_t>(std::min(gunner.lives + 1, shot_lives));
            break;
        default: // the wide sight, and 5, which is the same
            gunner.wide_steps = item_time;
            break;
        }
    }
}

void step_gunner(World& world, int player) {
    MonkeyShot& shot = world.shot;
    Gunner& gunner = shot.gunners[static_cast<std::size_t>(player)];
    const Player& who = world.players[static_cast<std::size_t>(player)];
    take_life(gunner);
    step_powers(gunner);
    // the stop watch: only its player aims
    const bool stopped = shot.stop_steps > 0 && shot.stopper != player;
    if (gunner.lives > 0 && gunner.gun != 5 && !stopped) {
        move_sight(gunner, who.input);
        const int lock = lock_on(shot, gunner);
        gunner.lock_steps = lock >= 0 && lock == gunner.lock ? static_cast<std::uint8_t>(std::min(gunner.lock_steps + 1, 10))
                                                              : 0;
        gunner.lock = static_cast<std::int8_t>(lock);
    }
    if (!stopped) {
        step_gun(world, player);
    }
    if (gunner.lives > 0) {
        take_items(world, player);
    }
}

void push_shot_sights(MonkeyShot& shot) {
    push_sights(shot);
}

// decomp2: sh_item_drop
void drop_shot_item(World& world, Vec3 pos, int kind) {
    if (world.shot_rules.items == 0) {
        return;
    }
    for (ShotItem& item : world.shot.items) {
        if (item.kind != 0) {
            continue;
        }
        item = {};
        item.dest = {pixel_at_70 * static_cast<float>(to_int(-200 + 400 * shot_random01(world))),
                     pixel_at_70 * static_cast<float>(to_int(-125 + 250 * shot_random01(world))), -70};
        item.vel = {0, 3, 0};
        item.pos = pos;
        item.kind = static_cast<std::uint8_t>(std::clamp(kind, 0, 6) + 1);
        item.timer = 10 * fps;
        return;
    }
}

// decomp2: sh_items_main, sh_item_move: an item floats to its place on the screen; a taken one flies to
// 75 above its player's sight
void step_shot_items(World& world) {
    MonkeyShot& shot = world.shot;
    for (ShotItem& item : shot.items) {
        if (item.kind == 0) {
            continue;
        }
        item.timer -= 1;
        if (item.get_steps > 0) {
            item.get_steps -= 1;
            const Gunner& gunner = shot.gunners[item.player % max_players];
            const Vec3 to = shot_to_world(
                shot, {pixel_at_70 * gunner.site_x, pixel_at_70 * (75.0f + gunner.site_y), -70});
            item.pos = item.pos + (to - item.pos) * 0.2f;
        } else {
            const Vec3 to = shot_to_world(shot, item.dest);
            item.vel = item.vel + (to - item.pos) * (1.0f / 60);
            item.vel = {item.vel.x * 0.92f, item.vel.y * 0.94f, item.vel.z * 0.92f};
            item.pos = item.pos + item.vel;
        }
        if (item.timer <= 0 || item.get_steps == 1) {
            item.kind = 0;
        }
    }
}
