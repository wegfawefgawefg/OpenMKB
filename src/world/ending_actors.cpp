// Game 1's ending's monkeys: how each moves in its state, and its motions as numbers, frame by frame.
// decomp: ending.c ending_chara_main, ending_ape_thread; mot_ape.c u_advance_ape_anim
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/ending_steps.hpp"

// decomp: charaSpawnPos
static constexpr Vec3 spawn_spots[3] = {{0.0f, 10.0f, 5.5f}, {-1.2f, 10.0f, 5.0f}, {1.2f, 10.0f, 5.0f}};
// decomp: charaSpawnPos2, where they walk in from
static constexpr Vec3 walk_spots[4] = {{0.0f, 10.0f, 4.0f}, {-0.1f, 10.0f, 5.5f}, {0.1f, 10.0f, 6.5f}, {0.0f, 10.0f, 9.5f}};
// decomp: charaBananaPlacements, where they sit in the house
static constexpr Vec3 house_spots[3] = {{0.7f, -0.4f, 0.7f}, {-0.675f, 0.0f, 0.75f}, {0.0200000014156f, -0.4f, 1.1f}};

static void to_floor(World& world, const Stage& stage, EndingActor& actor) {
    const FloorHit floor = find_floor(world, stage, actor.pos);
    if (floor.hit) {
        actor.pos = floor.pos;
        actor.pos.y += 0.4f;
    }
}

static void land(World& world, const Stage& stage, EndingActor& actor) {
    const FloorHit floor = find_floor(world, stage, actor.pos);
    actor.vel = actor.vel * 0.99f;
    actor.vel.y += -0.0080000003799796104f;
    actor.pos = actor.pos + actor.vel;
    if (floor.hit && floor.pos.y > actor.pos.y - 0.5f - 0.1f) {
        if (actor.vel.y < -0.10000000149011612f) {
            ending_sound(world, 0x69);
        }
        actor.pos.y = 0.5f + floor.pos.y - 0.1f;
        if (actor.vel.y < 0) {
            actor.vel.y *= -0.60000002384185791f;
        }
        actor.state = 11; // the view flashes where it lands (ET_COLIFLASH)
    }
}

// decomp: ending_chara_main
static void step_actor(World& world, const Stage& stage, EndingActor& actor, int i) {
    switch (actor.state) {
    case 1: {
        actor.state = 2;
        actor.flags = static_cast<std::uint8_t>(actor.flags & ~ending_actor_hidden);
        actor.next_motion = 0;
        actor.turn[0] = actor.turn[1] = actor.turn[2] = 0;
        const float t = actor.timer;
        actor.pos = {0, 20.0f - 0.5f * (-0.004f * (t * t)), -60};
        actor.vel = {0, 0, 0};
        break;
    }
    case 2:
        actor.vel.y += -0.004f;
        actor.pos.y += actor.vel.y;
        actor.timer -= 1;
        if (actor.timer <= 0) {
            actor.state = 3;
            actor.pos = {0, 20, -60};
        }
        break;
    case 3:
        actor.vel = actor.vel * 0.92f;
        actor.vel.y += -0.004f;
        actor.vel.x += 0.05f * -actor.pos.x;
        actor.vel.y += 0.05f * (20.0f - actor.pos.y);
        actor.vel.z += 0.05f * (-60.0f - actor.pos.z);
        actor.pos = actor.pos + actor.vel;
        break;
    case 4:
        actor.state = 5;
        actor.timer = 0;
        actor.vel.z = 0;
        [[fallthrough]];
    case 5:
        actor.vel.z += 0.000075f * static_cast<float>(actor.timer);
        actor.pos.z += actor.vel.z;
        actor.timer += 1;
        break;
    case 6:
        actor.state = 7;
        actor.flags = static_cast<std::uint8_t>(actor.flags & ~ending_actor_hidden);
        actor.next_motion = 3;
        actor.turn[0] = actor.turn[1] = actor.turn[2] = 0;
        actor.pos = {0, 0, 0};
        actor.vel = {0, 0, 0};
        actor.ball = static_cast<std::int8_t>(ending_ball(world));
        actor.ball_turn[0] = static_cast<std::int16_t>(ending_rand(world) & 0x7FFF);
        actor.ball_turn[1] = static_cast<std::int16_t>(ending_rand(world) & 0x7FFF);
        actor.ball_turn[2] = static_cast<std::int16_t>(ending_rand(world) & 0x7FFF);
        [[fallthrough]];
    case 7:
        if (actor.timer > 0) {
            actor.timer -= 1;
            actor.vel.y += 0.009799992f;
        } else {
            actor.vel = actor.vel * 0.92f;
        }
        actor.pos = actor.pos + actor.vel;
        actor.turn[1] = static_cast<std::int16_t>(actor.turn[1] - 0x30);
        actor.ball_turn[1] = static_cast<std::int16_t>(actor.ball_turn[1] - 0x40);
        break;
    case 8:
        actor.vel.y += 0.009799992f;
        actor.pos.y += actor.vel.y;
        actor.timer -= 1;
        if (actor.timer < 0) {
            actor.state = 0;
            actor.flags |= ending_actor_hidden;
        }
        break;
    case 9: {
        actor.state = 10;
        actor.flags = static_cast<std::uint8_t>(actor.flags & ~ending_actor_hidden);
        actor.next_motion = 0x12;
        actor.turn[0] = actor.turn[2] = 0;
        actor.turn[1] = static_cast<std::int16_t>(i * 0x10000 / 3);
        Mtx turn = identity();
        rotate_y(turn, actor.turn[1] + 0x8000);
        actor.pos = transform_vector(turn, {0, 0, -5});
        actor.pos.y += 30.0f + 5.0f * ending_rand_float(world);
        actor.vel = {0, -0.20000000298023224f, 0};
        actor.ball = static_cast<std::int8_t>(i == ending_monkey(world) ? ending_ball(world) : ending_rand(world) & 3);
        actor.ball_turn[0] = static_cast<std::int16_t>(ending_rand(world) & 0x7FFF);
        actor.ball_turn[1] = static_cast<std::int16_t>(ending_rand(world) & 0x7FFF);
        actor.ball_turn[2] = static_cast<std::int16_t>(ending_rand(world) & 0x7FFF);
        [[fallthrough]];
    }
    case 10: {
        const FloorHit floor = find_floor(world, stage, actor.pos);
        if (actor.vel.y < 0 && floor.hit && 0.5f + (actor.pos.y - floor.pos.y) < -15.0f * actor.vel.y) {
            actor.vel.y += 0.012000000104308128f;
        }
        land(world, stage, actor);
        break;
    }
    case 11:
        land(world, stage, actor);
        break;
    case 16: {
        actor.state = 0;
        actor.next_motion = 0xC;
        actor.pos = spawn_spots[i % 3];
        const FloorHit floor = find_floor(world, stage, actor.pos);
        if (floor.hit) {
            actor.pos = floor.pos;
            actor.pos.y += 0.4f;
        }
        actor.turn[0] = actor.turn[2] = 0;
        actor.turn[1] = static_cast<std::int16_t>(arc_tangent(actor.pos.x, actor.pos.z));
        actor.ball = -1;
        break;
    }
    case 17: {
        actor.state = 18;
        actor.next_motion = 0xD;
        const int mine = ending_monkey(world);
        actor.pos = walk_spots[mine == 3 ? i : (i + 3 - mine) % 3];
        to_floor(world, stage, actor);
        actor.turn[0] = actor.turn[1] = actor.turn[2] = 0;
        const float t = 1.0f / static_cast<float>(world.ending.timer);
        actor.vel = {-actor.pos.x * t, 0, -4.5f * t * (1.0f + 0.1f * ending_rand_float(world))};
        break;
    }
    case 18:
    case 20:
        actor.pos = actor.pos + actor.vel;
        if (actor.state == 20 && actor.pos.z < 3.45f) {
            actor.state = 0;
            actor.next_motion = 9;
            actor.pos.z = 3.45f;
        }
        break;
    case 19: {
        actor.state = 20;
        actor.timer = world.ending.timer;
        actor.next_motion = 0xD;
        actor.pos = walk_spots[i];
        actor.pos.y = 0;
        actor.turn[0] = actor.turn[1] = actor.turn[2] = 0;
        const float t = 1.0f / static_cast<float>(actor.timer);
        actor.vel = {-actor.pos.x * t, 0, (3.45f - actor.pos.z) * t};
        break;
    }
    case 21:
        actor.state = 0;
        actor.next_motion = 0xE;
        actor.pos = house_spots[i % 3];
        actor.turn[0] = 0;
        actor.turn[1] = static_cast<std::int16_t>(0x8000);
        actor.turn[2] = 0;
        actor.held = i == 0 ? ending_held_aiai : i == 1 ? ending_held_meemee : ending_held_none;
        break;
    default:
        break;
    }
}

void step_ending_actors(World& world, const Stage& stage) {
    for (int i = 0; i < 4; ++i) {
        EndingActor& actor = world.ending.actors[i];
        if (actor.monkey <= 3) {
            step_actor(world, stage, actor, i);
        }
    }
}

static const EndingMotion* motion_of(const EndingMotions& motions, const EndingActor& actor) {
    if (actor.monkey > 3 || actor.playing < 0 || actor.playing >= ending_motion_codes) {
        return nullptr;
    }
    const EndingMotion& motion = motions.monkeys[actor.monkey][static_cast<std::size_t>(actor.playing)];
    return motion.frames > 0 ? &motion : nullptr;
}

int ending_frames(const EndingMotions& motions, const EndingActor& actor) {
    const EndingMotion* motion = motion_of(motions, actor);
    return motion ? motion->frames : 0;
}

static bool at_end(const EndingMotions& motions, const EndingActor& actor) {
    return actor.frame == ending_frames(motions, actor) - 1;
}

// GonGon's chains of motions, everyone's 14 into 15. decomp: ending_ape_thread
static void chain(const EndingMotions& motions, EndingActor& actor) {
    const bool end = at_end(motions, actor);
    const bool asked = actor.next_motion != -1;
    if (actor.monkey == 3) {
        switch (actor.motion) {
        case 9: actor.motion = end ? 8 : actor.motion; return;
        case 8: actor.motion = end ? 10 : actor.motion; return;
        case 10: actor.motion = end ? 14 : actor.motion; return;
        case 14: actor.motion = end ? 11 : actor.motion; return;
        case 11: actor.motion = end ? 15 : actor.motion; return;
        case 17: actor.motion = end ? 16 : actor.motion; return;
        case 15:
            if (asked && end) {
                actor.motion = actor.next_motion;
                actor.next_motion = -1;
            }
            return;
        default:
            break;
        }
    } else if (actor.motion == 14) {
        actor.motion = end ? 15 : actor.motion;
        return;
    } else if (actor.motion == 15) {
        if (end) {
            actor.motion = 14;
        }
    }
    if (asked) {
        actor.motion = actor.next_motion;
        actor.next_motion = -1;
    }
}

// decomp: new_ape_stat_motion, ape_skel_anim_main, u_advance_ape_anim
// decomp: the end of ending_ape_thread, their cheers in the last close-ups
static void cheer(World& world, const EndingActor& actor) {
    if ((world.ending.flags & ending_flag_cheer) == 0) {
        return;
    }
    const int frame = actor.frame;
    switch (actor.monkey * 32 + actor.playing) {
    case 0 * 32 + 14:
        if (frame == 0x16) {
            ending_sound(world, 0xB3);
        } else if (frame == 0x44) {
            ending_sound(world, 0xE8);
        }
        break;
    case 1 * 32 + 15:
        if (frame == 0xC) {
            ending_sound(world, 0x105);
        } else if (frame == 0x50 || frame == 0x66) {
            ending_sound(world, 0x12F);
        } else if (frame == 0x76) {
            ending_sound(world, 0x1FF);
        }
        break;
    case 1 * 32 + 14:
        if (frame == 0x12) {
            ending_sound(world, 0xFC);
        }
        break;
    case 2 * 32 + 14:
        if (frame == 0x24) {
            ending_sound(world, 0x16B);
        }
        break;
    default:
        break;
    }
}

void animate_ending_actors(World& world, const EndingMotions& motions) {
    for (EndingActor& actor : world.ending.actors) {
        if (actor.monkey > 3) {
            continue;
        }
        chain(motions, actor);
        if (actor.motion != actor.playing) {
            actor.playing = actor.motion;
            actor.frame = 1;
            actor.fraction = 0;
            actor.flags = static_cast<std::uint8_t>(actor.flags & ~ending_actor_stopped);
        }
        const EndingMotion* motion = motion_of(motions, actor);
        if (!motion) {
            continue;
        }
        actor.fraction += motion->rate;
        if (actor.fraction >= 1) {
            if (actor.flags & ending_actor_stopped) {
                actor.fraction = 0;
            } else {
                while (actor.fraction >= 1) {
                    actor.frame = static_cast<std::int16_t>(actor.frame + 1);
                    actor.fraction -= 1;
                }
            }
        }
        if (actor.frame >= motion->frames) {
            if (actor.flags & ending_actor_once) {
                actor.flags |= ending_actor_stopped;
                actor.frame = static_cast<std::int16_t>(motion->frames - 1);
            } else {
                actor.frame = static_cast<std::int16_t>(motion->loop_frame);
            }
        }
        cheer(world, actor);
    }
}
