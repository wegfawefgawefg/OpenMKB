// Game 1's ending after Advanced and after Expert. decomp: ending.c ending_state_advanced_*,
// ending_state_expert_intro_*, _dialogue_*, _fallbanana_*
#include "math/mtx.hpp"
#include "world/ending_steps.hpp"

static void clear_aim(EndingAim& aim) {
    const std::uint8_t cuts = aim.cuts;
    aim = {};
    aim.cuts = static_cast<std::uint8_t>(cuts + 1);
}

// decomp: ending_state_advanced_intro_init
void advanced_intro_init(World& world) {
    Ending& ending = world.ending;
    ending.next_state = 8;
    ending.timer = 390;
    ending_set_actor(ending, 0, ending_monkey(world));
    EndingActor& actor = ending.actors[0];
    actor.state = 6;
    actor.timer = static_cast<std::int16_t>(ending.timer - 180);
    EndingAim& aim = ending.aim;
    clear_aim(aim);
    aim.eye_mode = 1;
    aim.eye = {-1, 20, -1};
    aim.eye_vel.y = 10.0f / static_cast<float>(ending.timer - 300);
    aim.look_mode = 1;
    ending_sound(world, 0x232);
}

// a new ball round it and the camera somewhere about it, drifting. decomp: cases 67 and 60
static void new_ball(World& world, float away, int steps) {
    Ending& ending = world.ending;
    EndingActor& actor = ending.actors[0];
    actor.flags = static_cast<std::uint8_t>(actor.flags & ~(ending_actor_once | ending_actor_stopped));
    actor.ball = static_cast<std::int8_t>(ending_ball(world));
    const float per = 1.0f / static_cast<float>(steps);
    const float reach = away * (0.9f + 0.2f * ending_rand_float(world));
    EndingAim& aim = ending.aim;
    aim.cuts = static_cast<std::uint8_t>(aim.cuts + 1);
    aim.eye_mode = 1;
    Mtx turn = identity();
    rotate_y(turn, ending_rand(world) & 0x7FFF);
    rotate_x(turn, ending_rand(world) & 0x7FFF);
    aim.eye = transform_vector(turn, {0, 0, reach}) + actor.pos;
    rotate_y(turn, (ending_rand(world) & 0x7FF) - 0x400);
    rotate_x(turn, (ending_rand(world) & 0x7FF) - 0x400);
    const Vec3 to = transform_vector(turn, {0, 0, reach}) + actor.pos;
    aim.eye_vel = (to - aim.eye) * per;
}

// decomp: advancedIntroVoices, advancedIntroVoices2, ending_state_advanced_intro_main
void advanced_intro(World& world, const EndingMotions& motions) {
    static constexpr int voices[4] = {0xEC, 0x115, 0x16D, 0x173};
    static constexpr int voices2[4] = {0xB5, 0xFF, 0x138, 0x192};
    Ending& ending = world.ending;
    EndingActor& actor = ending.actors[0];
    EndingAim& aim = ending.aim;
    const int frames = ending_frames(motions, actor);
    switch (ending.timer) {
    case 375:
        aim.look_mode = 2;
        aim.look_actor = 0;
        aim.look_joint = 0;
        aim.look_at = {0, 0, 0};
        ending_sound(world, voices[actor.monkey & 3]);
        break;
    case 300:
        aim.eye_mode = 2;
        aim.eye_actor = 0;
        aim.eye_joint = 0;
        aim.eye_at = {0, 0, -2};
        break;
    case 67:
        new_ball(world, 1.25f, ending.timer - 56);
        break;
    case 60:
        new_ball(world, 10.0f, ending.timer);
        break;
    case 105:
    case 66:
    case 59:
        actor.next_motion = 4;
        break;
    case 104:
    case 65:
    case 58:
        if (actor.playing != 4) {
            ending.timer += 1;
        } else {
            actor.flags |= ending_actor_once;
        }
        break;
    case 75:
    case 64:
    case 57:
        if (actor.frame == frames >> 1) {
            ending_sound(world, voices2[actor.monkey & 3]);
        }
        if (actor.frame > frames - 0x10) {
            actor.ball = -1; // in pieces (the view's)
            ending_sound(world, 0x233);
        } else {
            ending.timer += 1;
        }
        break;
    case 74:
    case 63:
    case 56:
        if (actor.frame != frames - 1 && (actor.flags & ending_actor_stopped) == 0) {
            ending.timer += 1;
        } else {
            aim.eye_mode = 3; // stays where it is, drifting on
        }
        break;
    default:
        break;
    }
    if (ending.timer != 0) {
        ending.timer -= 1;
    }
    if (ending.timer == 0) {
        ending.next_state = static_cast<std::uint8_t>(EndingState::advanced_dialogue);
    }
}

void start_ending_speech(World& world, int talker);

// decomp: ending_state_advanced_dialogue_init
void advanced_dialogue_init(World& world) {
    Ending& ending = world.ending;
    ending.next_state = 10;
    ending.timer = 60;
    start_ending_speech(world, 0);
    EndingAim& aim = ending.aim;
    const std::uint8_t cuts = aim.cuts;
    aim = {};
    aim.cuts = cuts;
    aim.eye_mode = 2;
    aim.eye_joint = 5;
    aim.eye_at = {1.5f, 0, 0.3f};
    aim.look_mode = 2;
    aim.look_joint = 5;
    aim.look_at = {0, 0, 0.3f};
    EndingActor& actor = ending.actors[0];
    actor.next_motion = 6;
    actor.flags = static_cast<std::uint8_t>(actor.flags & ~ending_actor_once);
}

// decomp: ending_state_advanced_end_init
void advanced_end_init(World& world) {
    Ending& ending = world.ending;
    ending.next_state = 12;
    ending.timer = 540;
    ending.actors[0].next_motion = 7;
}

// decomp: advancedEndVoices, ending_state_advanced_end_main
void advanced_end(World& world, const EndingMotions& motions) {
    static constexpr int voices[4] = {0xEA, 0x102, 0x16D, 0x173};
    Ending& ending = world.ending;
    EndingActor& actor = ending.actors[0];
    EndingAim& aim = ending.aim;
    switch (ending.timer) {
    case 539:
        if (actor.playing != 7) {
            ending.timer += 1;
        } else {
            actor.flags |= ending_actor_once;
            aim.look_mode = 2;
            aim.look_actor = 0;
            aim.look_joint = 5;
            aim.look_at = {0, 0, 0};
        }
        break;
    case 538:
        if (actor.frame > ending_frames(motions, actor) - 8) {
            actor.state = 8;
            actor.timer = static_cast<std::int16_t>(ending.timer - 420);
            aim.eye_mode = 3;
            aim.drag = 1;
            ending_sound(world, 0x232);
            ending_sound(world, voices[actor.monkey & 3]);
        } else {
            ending.timer += 1;
        }
        break;
    case 420:
        ending.flags |= ending_flag_face;
        break;
    case 240:
        ending.flags &= ~ending_flag_face;
        break;
    case 30:
        ending_sound(world, 0x22F);
        break;
    default:
        break;
    }
    const int t = ending.timer;
    if (t < 420 && t > 360) {
        ending.face = 0.5f + 0.5f * (-0.016666668f * static_cast<float>(360 - t));
    } else if (t < 300 && t > 240) {
        ending.face = 0.5f + 0.5f * (1.0f - (-0.016666668f * static_cast<float>(240 - t)));
    }
    if (t < 420 && t > 240) {
        ending.face_side = 0.6f + 0.19999999f * (-0.0055555557f * static_cast<float>(240 - t));
    }
    if (t < 300 && t > 0 && world.tick % 90 == 0) {
        ending_sound(world, 0x22E);
    }
    aim.eye_vel = aim.eye_vel * 0.99f;
    if (ending.timer != 0) {
        ending.timer -= 1;
    }
    if (ending.timer == 0) {
        ending.next_state = static_cast<std::uint8_t>(EndingState::end);
    }
}

// decomp: ending_state_expert_intro_init
void expert_intro_init(World& world) {
    Ending& ending = world.ending;
    ending.next_state = 14;
    ending.timer = 180;
    for (int i = 0; i < 4; ++i) {
        ending_set_actor(ending, i, i);
    }
    ending.actors[0].state = ending.actors[1].state = ending.actors[2].state = 9;
    EndingAim& aim = ending.aim;
    clear_aim(aim);
    aim.eye_mode = 1;
    Mtx turn = identity();
    rotate_y(turn, ending.timer * 4);
    aim.eye = transform_vector(turn, {0, 20, 10});
    aim.look_mode = 1;
    const int mine = ending_monkey(world);
    if (mine == 3) {
        EndingActor& actor = ending.actors[3];
        actor.flags = static_cast<std::uint8_t>(actor.flags & ~ending_actor_hidden);
        actor.next_motion = 0x12;
        actor.pos = {-20.38f, -2.34f, -20.39f};
        actor.ball = static_cast<std::int8_t>(ending_ball(world));
        actor.ball_turn[0] = static_cast<std::int16_t>(ending_rand(world) & 0x7FFF);
        actor.ball_turn[1] = static_cast<std::int16_t>(ending_rand(world) & 0x7FFF);
        actor.ball_turn[2] = static_cast<std::int16_t>(ending_rand(world) & 0x7FFF);
    }
}

// decomp: ending_state_expert_intro_main
void expert_intro(World& world) {
    Ending& ending = world.ending;
    Mtx turn = identity();
    rotate_y(turn, ending.timer * 4);
    ending.aim.eye = transform_vector(turn, {0, 20, 12});
    if (ending.timer != 0) {
        ending.timer -= 1;
    }
    if (ending.timer == 0) {
        ending.next_state = static_cast<std::uint8_t>(EndingState::expert_dialogue);
    }
}

static Mtx actor_frame(const EndingActor& actor) {
    Mtx at = translation(actor.pos);
    rotate_y(at, actor.turn[1]);
    rotate_x(at, actor.turn[0]);
    rotate_z(at, actor.turn[2]);
    return at;
}

// the eye sliding across in front of the talker. decomp: ending_state_expert_dialogue_main
void expert_dialogue_eye(World& world) {
    Ending& ending = world.ending;
    const float t = static_cast<float>(ending.timer) / 300.0f;
    ending.aim.eye = transform_point(actor_frame(ending.actors[ending_monkey(world)]), {-4.0f * (t - 0.5f), -0.2f, -2.0f});
}

// decomp: ending_state_expert_dialogue_init
void expert_dialogue_init(World& world) {
    Ending& ending = world.ending;
    ending.next_state = 16;
    ending.timer = 300;
    const int mine = ending_monkey(world);
    EndingActor& actor = ending.actors[mine];
    EndingAim& aim = ending.aim;
    aim.cuts = static_cast<std::uint8_t>(aim.cuts + 1);
    aim.eye_mode = 1;
    expert_dialogue_eye(world);
    aim.eye_vel = {0, 0, 0};
    aim.look_mode = 1;
    aim.look = transform_point(actor_frame(actor), {0, 0.2f, 0});
    aim.look_vel = {0, 0, 0};
    actor.looks = 1;
    start_ending_speech(world, mine);
    actor.next_motion = mine != 3 ? 0xB : 0xC;
    for (EndingActor& each : ending.actors) {
        each.flags |= ending_actor_shadows;
    }
}

// decomp: ending_state_expert_fallbanana_init, ending_hgate_start
void expert_fall_banana_init(World& world) {
    Ending& ending = world.ending;
    ending.next_state = 18;
    ending.timer = 480;
    start_ending_gate(world, ending.timer - 420);
}

// decomp: fallBananaVoices, ending_state_expert_fallbanana_main
void expert_fall_banana(World& world) {
    static constexpr int voices[3] = {0xE4, 0x127, 0x14A};
    Ending& ending = world.ending;
    EndingAim& aim = ending.aim;
    const int mine = ending_monkey(world);
    switch (ending.timer) {
    case 479: {
        aim.cuts = static_cast<std::uint8_t>(aim.cuts + 1);
        const float per = 1.0f / static_cast<float>(ending.timer - 360);
        aim.eye_mode = 1;
        aim.eye = {0, 0, 6.5f};
        aim.eye_vel = {-aim.eye.x * per, (1.5f - aim.eye.y) * per, (6.0f - aim.eye.z) * per};
        aim.look_mode = 1;
        aim.look = ending.gate.pos;
        aim.look_vel = {0, 0, 0};
        break;
    }
    case 420:
        ending_sound(world, 0x234);
        break;
    case 360: {
        for (int i = 0; i < 3; ++i) {
            ending.actors[i].next_motion = 8;
        }
        ending_sound(world, voices[mine % 3]);
        clear_aim(aim);
        const Mtx at = actor_frame(ending.actors[mine % 3]);
        aim.eye_mode = 1;
        aim.eye = transform_point(at, {1, 3, -4});
        aim.eye_vel.y = (8.0f - aim.eye.y) / static_cast<float>(ending.timer);
        aim.look = transform_point(at, {0, 0.2f, 0});
        break;
    }
    case 300: {
        const float per = 1.0f / static_cast<float>(ending.timer);
        aim.eye_vel.x = aim.eye.x * per;
        aim.eye_vel.z = aim.eye.z * per;
        aim.look_vel = {-aim.look.x * per, (40.0f - aim.look.y) * per, -aim.look.z * per};
        break;
    }
    case 120:
        for (int i = 0; i < 3; ++i) {
            EndingActor& actor = ending.actors[i];
            actor.state = 16;
            actor.looks = 2;
            actor.look = {0, 4, 0};
            actor.next_motion = 0xC;
        }
        ending.actors[3].ball = -1;
        break;
    case 30:
        ending_sound(world, 0x22F);
        break;
    default:
        break;
    }
    if (ending.timer < 479 && ending.timer > 420) {
        aim.look = ending.gate.pos;
    }
    if (ending.timer < 420 && ending.timer > 0 && world.tick % 90 == 0) {
        ending_sound(world, 0x22E);
    }
    ending.timer -= 1;
    if (ending.timer < 0) {
        ending.next_state = static_cast<std::uint8_t>(EndingState::expert_house);
    }
}
