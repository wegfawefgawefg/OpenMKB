// Game 1's ending after Expert, from the house on: the house dropped on the island, the bananas piled
// in it, the three walking in, GonGon knocking the door in, the bananas tumbling out and the last
// close-ups. decomp: ending.c ending_state_expert_house_* to _gorcam_*, ending_hgate_*
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/ending_steps.hpp"

// decomp: CAMERA_FOREACH(camera->subState = 0;): the camera is placed afresh
static void cut(EndingAim& aim) {
    aim.cuts = static_cast<std::uint8_t>(aim.cuts + 1);
    aim.glide = ending_glide_none;
}

static void glide(Ending& ending, std::uint8_t kind, int steps) {
    ending.aim.glide = kind;
    ending.aim.glide_at = ending.steps;
    ending.aim.glide_steps = static_cast<std::uint8_t>(steps);
}

static void look_at_joint(EndingAim& aim, int actor, int joint, Vec3 at) {
    aim.look_mode = 2;
    aim.look_actor = static_cast<std::uint8_t>(actor);
    aim.look_joint = static_cast<std::uint8_t>(joint);
    aim.look_at = at;
}

static void count_down(Ending& ending, int next) {
    ending.timer = static_cast<std::int16_t>(ending.timer - 1);
    if (ending.timer < 0) {
        ending.next_state = static_cast<std::uint8_t>(next);
    }
}

// decomp: ending_hgate_start
void start_ending_gate(World& world, int fall) {
    EndingGate& gate = world.ending.gate;
    gate = {};
    gate.state = 1;
    gate.timer = static_cast<std::int16_t>(fall);
}

static void shake_gate(World& world) {
    EndingGate& gate = world.ending.gate;
    gate.shake.x += 0.1f * (ending_rand_float(world) - 0.5f);
    gate.shake.y += 0.1f * (ending_rand_float(world) - 0.5f);
    gate.shake.z += 0.1f * (ending_rand_float(world) - 0.5f);
}

static std::int16_t add16(std::int16_t a, float b) {
    return static_cast<std::int16_t>(static_cast<float>(a) + b);
}

// decomp: ending_hgate_main
void step_ending_gate(World& world) {
    EndingGate& gate = world.ending.gate;
    switch (gate.state) {
    case 0:
        return;
    case 1: {
        gate.state = 2;
        gate.wall_vel = {0, 0, 0};
        const float fall = gate.timer;
        gate.pos = {0, -0.5f * (fall * (2.0f * -0.1f + -0.002f * fall)), 0};
        gate.wall_vel.y = -0.1f; // unk14, the fall's velocity, kept here
        [[fallthrough]];
    }
    case 2:
        gate.wall_vel.y += -0.002f;
        gate.pos.y += gate.wall_vel.y;
        if (gate.pos.y <= 0) {
            gate.pos.y = 0;
            gate.wall_vel.y = 0;
            gate.state = 3;
            shake_gate(world);
        }
        gate.wall = {0.4f + gate.pos.x, gate.pos.y, 2.95f + gate.pos.z};
        break;
    case 3:
        if (world.ending.flags & ending_flag_door) {
            gate.spin[1] = static_cast<std::int16_t>((-0x4000 - gate.turn[1]) >> 7);
            gate.turn[1] = static_cast<std::int16_t>(gate.turn[1] + gate.spin[1]);
        } else {
            gate.spin[1] = static_cast<std::int16_t>(gate.spin[1] + static_cast<int>(-0.05f * gate.turn[1]));
            gate.turn[1] = static_cast<std::int16_t>(gate.turn[1] + gate.spin[1]);
            if (gate.turn[1] > 0) {
                gate.turn[1] = 0;
                if (gate.spin[1] > 0) {
                    if (gate.spin[1] > 0x800) {
                        shake_gate(world);
                    }
                    gate.spin[1] = static_cast<std::int16_t>(static_cast<float>(gate.spin[1]) * -0.4f);
                }
            }
        }
        break;
    case 4:
        gate.state = 5;
        gate.timer = 60;
        gate.spin[0] = add16(gate.spin[0], 768.0f * (ending_rand_float(world) - 0.5f));
        gate.spin[1] = add16(gate.spin[1], 768.0f * (ending_rand_float(world) - 0.5f));
        gate.spin[2] = add16(gate.spin[2], 2304.0f * (ending_rand_float(world) - 0.5f));
        shake_gate(world);
        [[fallthrough]];
    case 5:
        // the original's: each spin from the x one
        gate.spin[0] = static_cast<std::int16_t>(0.8f * static_cast<float>(gate.spin[0]));
        gate.spin[1] = static_cast<std::int16_t>(0.8f * static_cast<float>(gate.spin[0]));
        gate.spin[2] = static_cast<std::int16_t>(0.9f * static_cast<float>(gate.spin[0]));
        for (int i = 0; i < 3; ++i) {
            gate.turn[i] = static_cast<std::int16_t>(gate.turn[i] + gate.spin[i]);
        }
        gate.timer = static_cast<std::int16_t>(gate.timer - 1);
        if (gate.timer < 0) {
            gate.state = 6;
            gate.wall_vel = {0, 0, 0};
            gate.spin[0] = add16(gate.spin[0], 2304.0f * (ending_rand_float(world) - 0.5f));
            gate.spin[1] = add16(gate.spin[1], -2304.0f * -ending_rand_float(world));
            gate.spin[2] = add16(gate.spin[2], 2304.0f * (ending_rand_float(world) - 0.5f));
            shake_gate(world);
        }
        break;
    case 6:
        gate.wall_vel = gate.wall_vel * 0.98f;
        gate.wall_vel.y += -0.001f;
        gate.wall = gate.wall + gate.wall_vel;
        gate.spin[0] = static_cast<std::int16_t>(0.95f * static_cast<float>(gate.spin[0]));
        gate.spin[1] = static_cast<std::int16_t>(0.95f * static_cast<float>(gate.spin[0]));
        gate.spin[2] = static_cast<std::int16_t>(0.95f * static_cast<float>(gate.spin[0]));
        for (int i = 0; i < 3; ++i) {
            gate.turn[i] = static_cast<std::int16_t>(gate.turn[i] + gate.spin[i]);
        }
        break;
    default:
        break;
    }
    gate.shake = gate.shake * -0.85f;
}

// decomp: charaSpawnPos
static constexpr Vec3 spawn_spots[3] = {{0.0f, 10.0f, 5.5f}, {-1.2f, 10.0f, 5.0f}, {1.2f, 10.0f, 5.0f}};

// decomp: ending_state_expert_house_init
void expert_house_init(World& world) {
    Ending& ending = world.ending;
    ending.next_state = 20;
    ending.timer = 360;
    ending.flags |= ending_flag_house; // the view: ending_banana_init, set_house_ending_bananas
    EndingAim& aim = ending.aim;
    cut(aim);
    const std::uint8_t cuts = aim.cuts;
    aim = {};
    aim.cuts = cuts;
    const float per = 1.0f / static_cast<float>(ending.timer - 240);
    aim.eye_mode = 1;
    aim.eye = {0, 0.5f, 5.0f};
    aim.eye_vel = {-aim.eye.x * 2.0f * per, (2.1f - aim.eye.y) * per, (2.0f - aim.eye.z) * per};
    aim.look_mode = 1;
    aim.look = spawn_spots[ending_monkey(world) % 3];
    aim.look.y = 0;
    aim.look_vel = {2.0f * -aim.look.x * per, (0.4f - aim.look.y) * per, (6.0f - aim.look.z) * per};
    for (int i = 0; i < 3; ++i) {
        ending.actors[i].timer = static_cast<std::int16_t>(1.0f + 120.0f * ending_rand_float(world));
    }
}

// decomp: houseVoices, ending_state_expert_house_main
void expert_house(World& world) {
    static constexpr int voices[4] = {0xE8, 0x101, 0x16B, 0};
    Ending& ending = world.ending;
    EndingAim& aim = ending.aim;
    if (ending.timer == 240) {
        cut(aim);
        const float per = 1.0f / static_cast<float>(ending.timer);
        aim.eye_mode = 1;
        aim.eye = {-0.4f, -0.35f, 4.0f};
        aim.eye_vel = {(-0.6f - aim.eye.x) * per, (-0.3f - aim.eye.y) * per, (14.8f - aim.eye.z) * per};
        aim.look_mode = 1;
        aim.look = {0, 2.0f, 2.0f};
        aim.look_vel = {-aim.look.x * per, (2.5f - aim.look.y) * per, (2.0f - aim.look.z) * per};
    }
    // the original's loop runs over the first three
    for (int i = 0; i < 3; ++i) {
        EndingActor& actor = ending.actors[i];
        if (actor.timer != 0) {
            actor.timer = static_cast<std::int16_t>(actor.timer - 1);
            if (actor.timer == 0) {
                ending_sound(world, voices[actor.monkey & 3]);
            }
        }
    }
    count_down(ending, 21);
}

// decomp: ending_state_expert_walkin_init
void expert_walk_in_init(World& world) {
    Ending& ending = world.ending;
    ending.next_state = 22;
    ending.timer = 720;
    for (EndingActor& actor : ending.actors) {
        actor.flags |= ending_actor_hidden;
    }
    EndingAim& aim = ending.aim;
    cut(aim);
    const float per = 0.008333334f;
    aim.eye_mode = 1;
    aim.eye = {0, 0.2f, 5.0f};
    aim.eye_vel = {-aim.eye.x * per, (0.2f - aim.eye.y) * per, (4.5f - aim.eye.z) * per};
    aim.look_mode = 1;
    aim.look = {0, 0.2f, 3.5f};
    aim.look_vel = {-aim.look.x * per, (0.25f - aim.look.y) * per, (3.5f - aim.look.z) * per};
}

// decomp: ending_state_expert_walkin_main
void expert_walk_in(World& world) {
    Ending& ending = world.ending;
    EndingAim& aim = ending.aim;
    switch (ending.timer) {
    case 690:
        ending.flags |= ending_flag_door;
        ending_sound(world, 0x235);
        break;
    case 600:
        for (int i = 0; i < 3; ++i) {
            ending.actors[i].state = 17;
        }
        break;
    case 599: {
        for (int i = 0; i < 3; ++i) {
            ending.actors[i].flags = static_cast<std::uint8_t>(ending.actors[i].flags & ~ending_actor_hidden);
        }
        cut(aim);
        const float per = 1.0f / static_cast<float>(ending.timer - 216);
        aim.eye_mode = 1;
        aim.eye = {-2.0f, 0.3f, 5.0f};
        aim.eye_vel = {(-2.5f - aim.eye.x) * per, (0.4f - aim.eye.y) * per, (4.5f - aim.eye.z) * per};
        look_at_joint(aim, ending_monkey(world) % 3, 0, {0, 0, 0});
        break;
    }
    case 480:
        ending.actors[3].flags = static_cast<std::uint8_t>(ending.actors[3].flags & ~ending_actor_hidden);
        ending.actors[3].state = 19;
        break;
    case 216:
    case 138: {
        const float per = 1.0f / static_cast<float>(ending.timer - 60);
        const float z = ending.timer == 216 ? 3.5f : 4.5f;
        aim.eye_mode = 1;
        aim.eye_vel = {(2.0f - aim.eye.x) * per, (0.3f - aim.eye.y) * per, (z - aim.eye.z) * per};
        look_at_joint(aim, 3, 0, {0, 0, 0});
        if (ending.timer == 216) {
            ending_sound(world, 0x199);
        }
        break;
    }
    case 60:
        ending.flags = static_cast<std::uint8_t>(ending.flags & ~ending_flag_door);
        ending_sound(world, 0x236);
        aim.eye_mode = 1;
        aim.eye_vel = {0, 0, 0};
        break;
    default:
        break;
    }
    count_down(ending, 23);
}

// decomp: ending_state_expert_breakin_init
void expert_break_in_init(World& world) {
    Ending& ending = world.ending;
    ending.next_state = 24;
    ending.timer = 300;
    for (int i = 0; i < 3; ++i) {
        EndingActor& actor = ending.actors[i];
        actor.state = 21;
        actor.looks = 0;
        actor.flags = static_cast<std::uint8_t>(actor.flags & ~ending_actor_shadows);
    }
    EndingAim& aim = ending.aim;
    aim.eye_mode = 1;
    aim.eye = {2.0f, 0.3f, 4.5f};
    aim.eye_vel = {0, 0, 0};
    look_at_joint(aim, 3, 0, {0, 0, 0});
    ending_sound(world, 0x238);
    ending_sound(world, 0x17B);
}

// decomp: ending_state_expert_breakin_main
void expert_break_in(World& world) {
    Ending& ending = world.ending;
    const EndingActor& actor = ending.actors[3];
    const int frame = actor.frame;
    if (actor.playing == 8 && frame == 0x2A) {
        ending_sound(world, 0x181);
    }
    if (actor.playing == 0xA) {
        if (frame == 1) {
            ending_sound(world, 0x185);
        }
        if (frame == 0x14 || frame == 0x24 || frame == 0x34 || frame == 0x44) {
            ending_sound(world, 0x238);
        }
    }
    if (actor.playing == 0xB && frame == 0xB2) {
        ending_sound(world, 0x199);
    }
    if (actor.playing == 0xE && (frame == 0x10 || frame == 0x2E)) {
        ending_sound(world, 0x186);
    }
    if (actor.motion == 0xB && frame > 0xC3) {
        // the view: free_house_ending_bananas, by the state
        ending.next_state = 25;
        ending.flags |= ending_flag_seconds;
        ending.seconds = 0;
        ending_sound(world, 0x238);
    }
}

// decomp: ending_state_expert_end_init
void expert_end_init(World& world) {
    Ending& ending = world.ending;
    ending.next_state = 26;
    ending.timer = 480;
    ending.wait = 0;
    ending.gate.state = 4;
}

// decomp: ending_state_expert_end_main
void expert_end(World& world) {
    Ending& ending = world.ending;
    EndingAim& aim = ending.aim;
    switch (ending.timer) {
    case 465: {
        cut(aim);
        const float per = 1.0f / static_cast<float>(ending.timer - 300);
        aim.eye_mode = 0;
        aim.eye = {0, -0.34f, 5.0f};
        aim.eye_vel = {-aim.eye.x * per, (-0.25f - aim.eye.y) * per, (7.8f - aim.eye.z) * per};
        look_at_joint(aim, 3, 5, {0, 0, 0.6f});
        break;
    }
    case 405:
        aim.eye_mode = 1;
        break;
    case 300:
        aim.eye_vel = {0, 0, 0};
        break;
    case 210: {
        const float per = 1.0f / static_cast<float>(ending.timer - 150);
        aim.eye_mode = 1;
        aim.eye_vel = {-aim.eye.x * per, (0.7f - aim.eye.y) * per, (4.2f - aim.eye.z) * per};
        // from where the camera looks now to (0, 0.1, 0) by 90
        aim.look_mode = 1;
        aim.look = {0, 0.1f, 0};
        aim.look_vel = {0, 0, 0};
        glide(ending, ending_glide_look, ending.timer - 90);
        break;
    }
    case 150: {
        const float per = 1.0f / static_cast<float>(ending.timer - 90);
        aim.eye_vel = {-aim.eye.x * per, (-0.4f - aim.eye.y) * per, (2.6f - aim.eye.z) * per};
        ending_sound(world, 0xEE);
        ending_sound(world, 0x102);
        ending_sound(world, 0x16D);
        break;
    }
    case 90:
        aim.eye_vel = {0, 0, 0};
        aim.look_vel = {0, 0, 0};
        break;
    default:
        break;
    }
    if (ending.timer != 0) {
        ending.timer -= 1;
    }
    if (ending.timer == 0) {
        ending.next_state = static_cast<std::uint8_t>(ending_monkey(world) != 3 ? 27 : 29);
    }
}

// the white fade over the last 120, then the end
static void fade_out(World& world) {
    Ending& ending = world.ending;
    if (ending.timer == 0 && ending.wait == 0) {
        ending.wait = 120;
    }
    if (ending.wait != 0) {
        ending.wait -= 1;
        if (ending.wait == 0) {
            ending.next_state = static_cast<std::uint8_t>(EndingState::end);
        }
    }
}

// decomp: ending_state_expert_gorcam_init, _apecam_init
void expert_camera_init(World& world, bool gorilla) {
    Ending& ending = world.ending;
    ending.next_state = static_cast<std::uint8_t>(gorilla ? 30 : 28);
    ending.timer = static_cast<std::int16_t>(gorilla ? 330 : 630);
    ending.wait = 0;
}

// decomp: ending_state_expert_gorcam_main
void expert_gorilla_camera(World& world) {
    Ending& ending = world.ending;
    EndingAim& aim = ending.aim;
    const int mine = ending_monkey(world);
    const EndingActor& actor = ending.actors[mine];
    switch (ending.timer) {
    case 330: {
        cut(aim);
        const float per = 1.0f / static_cast<float>(ending.timer - 210);
        aim.eye_mode = 1;
        aim.eye = {actor.pos.x, actor.pos.y - 0.5f, actor.pos.z - 2.0f};
        aim.eye_vel = {0, 0.15f * per, per};
        look_at_joint(aim, mine, 5, {0, 0, 0.6f});
        ending_sound(world, 0x199);
        break;
    }
    case 210:
        aim.eye_vel = {0, 0, 0};
        break;
    case 180:
        ending.actors[3].next_motion = 0x11;
        cut(aim);
        aim.eye_mode = 1;
        aim.eye = {actor.pos.x, 0.5f + actor.pos.y, 2.5f + actor.pos.z};
        aim.eye_vel = {0, 0, 0};
        aim.look_mode = 1;
        aim.look = {actor.pos.x, 0.25f + actor.pos.y, actor.pos.z};
        aim.look_vel = {0, 0, 0};
        break;
    case 66:
        ending_sound(world, 0x188);
        break;
    default:
        break;
    }
    if (ending.timer != 0) {
        ending.timer -= 1;
    }
    if (ending.timer == 0 && ending.wait == 0) {
        // from where the camera is, out and up (the view's: it knows the camera)
        aim.eye_mode = 1;
        aim.eye_vel = {0, 0, 0};
        glide(ending, ending_glide_out, 120);
    }
    fade_out(world);
}

// decomp: apecamVoices, ending_state_expert_apecam_main
void expert_ape_camera(World& world) {
    static constexpr int voices[4] = {0xE8, 0x102, 0x16D, 0};
    Ending& ending = world.ending;
    EndingAim& aim = ending.aim;
    const int mine = ending_monkey(world);
    switch (ending.timer) {
    case 630:
    case 480:
    case 330: {
        if (ending.timer == 630) {
            ending.flags |= ending_flag_cheer;
        }
        cut(aim);
        const float per = 1.0f / static_cast<float>(ending.timer - 120);
        const int who = ending.timer == 630 ? (mine + 2) % 3 : ending.timer == 480 ? (mine + 1) % 3 : mine;
        const EndingActor& actor = ending.actors[who];
        const Vec3 out = with_length({actor.pos.x, 0, actor.pos.z}, 1.25f);
        aim.eye_mode = 1;
        aim.eye = {actor.pos.x + out.x, actor.pos.y, actor.pos.z + out.z};
        aim.eye_vel = {-0.5f * out.x * per, 0.5f * per, per * (1.0f + actor.pos.z - aim.eye.z)};
        look_at_joint(aim, who, 0, {0, 0, 0});
        break;
    }
    case 510:
    case 360:
    case 210:
        aim.eye_vel = {0, 0, 0};
        break;
    case 180:
        // on to before its face by 66 (the view's: it knows the joint)
        ending.actors[mine].next_motion = 0x10;
        aim.eye_mode = 1;
        glide(ending, ending_glide_face, ending.timer - 66);
        break;
    case 66:
        ending_sound(world, voices[mine]);
        aim.eye_vel = {0, 0, 0};
        break;
    default:
        break;
    }
    if (ending.timer != 0) {
        ending.timer -= 1;
    }
    fade_out(world);
}
