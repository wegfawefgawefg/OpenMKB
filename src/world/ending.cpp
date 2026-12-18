// Game 1's ending: its scenes one after the other, each an init and a main on modeCtrl's timer, the
// speech turned a page at a time by the leader's A. decomp: ending.c ending_init, ending_main and the
// ending_state_* functions; game.c submode_game_ending_*
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/course.hpp"
#include "world/ending_steps.hpp"

void start_ending_speech(World& world, int talker);
#include "world/step.hpp"
#include "world/theatre.hpp"

static constexpr std::uint8_t no_state = 0xFF;

int ending_rand(World& world) {
    world.random.state = world.random.state * 0x41C64E6Du + 0x3039u;
    return static_cast<int>((world.random.state >> 16) & 0x7FFF);
}

float ending_rand_float(World& world) {
    return static_cast<float>(ending_rand(world)) / 32767.0f;
}

void ending_sound(World& world, int id) {
    add_cue(world, CueKind::sound, world.leader, id, {}); // bits 11-14: louder than its usual
}

void ending_row(World& world, int row) {
    add_cue(world, CueKind::sound, world.leader, row | cue_sound_row, {});
}

// decomp: dialogueVoices
static constexpr int murmur_voices[4][2] = {{0xE8, 0xE8}, {0x101, 0x101}, {0x16D, 0x16D}, {0x186, 0x187}};

// decomp: characterDialogues[monkey][difficulty] (the party's lines: there are no play points)
int ending_line_count(int monkey, EndingKind kind) {
    return monkey == 3 && kind != EndingKind::beginner ? 4 : 2;
}

static EndingKind ending_kind(Course course) {
    switch (course) {
    case Course::advanced:
    case Course::advanced_extra:
        return EndingKind::advanced;
    case Course::expert:
    case Course::expert_extra:
    case Course::master:
        return EndingKind::expert;
    default:
        return EndingKind::beginner;
    }
}

int ending_monkey(const World& world) {
    return world.players[world.leader].monkey & 3;
}

int ending_ball(const World& world) {
    return world.players[world.leader].ball_colour & 3;
}

void start_ending(World& world) {
    set_end(world, StageEnd::ending);
    // each one's place in their own machine's table, for the name entry after it
    for (Player& player : world.players) {
        player.record = plays(player) && world.run.practice == 0 ? record_asked : record_unasked;
    }
    Ending& ending = world.ending;
    ending = {};
    ending.kind = ending_kind(world.run.course);
    ending.state = EndingState::start;
    ending.next_state = no_state;
    for (EndingActor& actor : ending.actors) {
        actor.monkey = 0xFF;
        actor.ball = -1;
        actor.next_motion = -1;
        actor.playing = -1;
    }
    for (Ball& ball : world.balls) {
        ball = {};
    }
    world.stage = ending_stage;
    world.started_stage = ending_stage;
    world.started_game = Game::one;
    add_cue(world, CueKind::sound, world.leader, 0x46 | (15 << 11), {});
}

// decomp: set_ending_chara
void ending_set_actor(Ending& ending, int i, int monkey) {
    EndingActor& actor = ending.actors[i];
    actor = {};
    actor.monkey = static_cast<std::uint8_t>(monkey);
    actor.flags = ending_actor_hidden;
    actor.motion = 12;
    actor.next_motion = -1;
    actor.playing = -1;
    actor.ball = -1;
}

static void aim_at_actor(EndingAim& aim, bool eye, int actor, int joint, Vec3 at) {
    if (eye) {
        aim.eye_mode = 2;
        aim.eye_actor = static_cast<std::uint8_t>(actor);
        aim.eye_joint = static_cast<std::uint8_t>(joint);
        aim.eye_at = at;
    } else {
        aim.look_mode = 2;
        aim.look_actor = static_cast<std::uint8_t>(actor);
        aim.look_joint = static_cast<std::uint8_t>(joint);
        aim.look_at = at;
    }
}

static void clear_aim(EndingAim& aim) {
    const std::uint8_t cuts = aim.cuts;
    aim = {};
    aim.cuts = cuts;
}

// the speech: two lines, then the rest. decomp: textbox_set_properties, textbox_add_text
static void open_page(World& world, int rows) {
    Ending& ending = world.ending;
    ending.page_lines = static_cast<std::uint8_t>(rows);
    ending.line = static_cast<std::uint8_t>(ending.line + rows);
    ending.lines = static_cast<std::uint8_t>(ending.lines - rows);
    ending.page_at = ending.steps;
    ending.box = 1;
}

void start_ending_speech(World& world, int talker) {
    Ending& ending = world.ending;
    ending.talker = static_cast<std::uint8_t>(talker);
    ending.line = 0;
    ending.lines = static_cast<std::uint8_t>(ending_line_count(ending_monkey(world), ending.kind));
    ending.wait = 30;
    ending.talk = 0;
    open_page(world, ending.lines < 2 ? ending.lines : 2);
}

// the murmurs while it talks, and A for the next page or the end
static void step_speech(World& world, EndingState after) {
    Ending& ending = world.ending;
    EndingActor& actor = ending.actors[ending.talker];
    ending.talk = static_cast<std::int16_t>(ending.talk - 1);
    if (ending.talk < 0) {
        ending_row(world, murmur_voices[actor.monkey & 3][ending.murmurs & 1]);
        ending.talk = static_cast<std::int16_t>(240.0f * (0.8f + 0.4f * ending_rand_float(world)));
        ending.murmurs = static_cast<std::uint8_t>(ending.murmurs + 1);
    }
    if (ending.wait != 0) {
        ending.wait -= 1;
    }
    const Player& leader = world.players[world.leader];
    const bool pressed = (leader.input.held & ~leader.last_input.held & button_a) != 0;
    const bool away = leader_away(world);
    if (ending.wait == 0 && (pressed || away)) {
        ending.wait = 30;
        if (ending.lines != 0) {
            open_page(world, ending.lines);
        } else {
            ending.next_state = static_cast<std::uint8_t>(after);
            ending.box = 2;
            ending.page_at = ending.steps;
        }
    }
    if (ending.timer != 0) {
        ending.timer -= 1;
    }
}

// decomp: ending_state_init
static void state_start(World& world) {
    Ending& ending = world.ending;
    ending.next_state = static_cast<std::uint8_t>(ending.kind == EndingKind::beginner   ? EndingState::beginner_intro
                                                  : ending.kind == EndingKind::advanced ? EndingState::advanced_intro
                                                                                        : EndingState::expert_intro);
}

// decomp: ending_state_beginner_intro_init
static void beginner_intro_init(World& world) {
    Ending& ending = world.ending;
    ending.next_state = 2;
    ending.timer = 420;
    ending_set_actor(ending, 0, ending_monkey(world));
    ending.actors[0].looks = 1;
    EndingAim& aim = ending.aim;
    clear_aim(aim);
    aim.cuts += 1;
    aim.eye_mode = 1;
    aim.eye = {0, 20, -64};
    aim.look_mode = 1;
    Mtx turn = identity();
    rotate_z(turn, ending_rand(world) & 0x7FFF);
    const Vec3 side = transform_vector(turn, {250, 0, 0});
    aim.look = {side.x, side.y + 20, side.z + 100};
}

// decomp: beginnerIntroVoices, ending_state_beginner_intro_main
static void beginner_intro(World& world) {
    static constexpr int voices[4] = {0xEA, 0x102, 0x142, 0x173};
    Ending& ending = world.ending;
    EndingActor& actor = ending.actors[0];
    EndingAim& aim = ending.aim;
    switch (ending.timer) {
    case 414:
        ending.banana = 1; // floats down for 234 steps (spawn_beginner_banana)
        break;
    case 308:
        ending_sound(world, 0x230);
        break;
    case 240:
        actor.state = 1;
        actor.timer = static_cast<std::int16_t>(ending.timer - 120);
        break;
    case 180: {
        const float per = 1.0f / static_cast<float>(ending.timer);
        aim.eye_vel = {-aim.eye.x * per, (20 - aim.eye.y) * per, (-61 - aim.eye.z) * per};
        break;
    }
    case 135:
        ending_row(world, voices[actor.monkey & 3]);
        break;
    case 120:
        ending.banana = 2; // take_beginner_banana
        ending_sound(world, 0x231);
        break;
    case 105:
        aim_at_actor(aim, false, 0, 0, {0, 0, 0});
        break;
    default:
        break;
    }
    if (ending.timer != 0) {
        ending.timer -= 1;
    }
    if (ending.timer == 0) {
        ending.next_state = static_cast<std::uint8_t>(EndingState::beginner_dialogue);
    }
}

// the eye bobbing over the monkey's head while it talks
static Vec3 beginner_bob(const World& world) {
    Mtx turn = identity();
    rotate_z(turn, static_cast<int>((world.tick << 6) & 0xFFFF));
    const Vec3 bob = transform_vector(turn, {0, 0.5f, 0});
    return {bob.x, bob.y * 0.5f + 20.75f, bob.z - 61.0f};
}

// decomp: ending_state_beginner_dialogue_init
static void beginner_dialogue_init(World& world) {
    Ending& ending = world.ending;
    ending.next_state = 4;
    ending.timer = 60;
    EndingAim& aim = ending.aim;
    clear_aim(aim);
    aim.cuts += 1;
    aim.eye_mode = 1;
    aim.eye = beginner_bob(world);
    aim_at_actor(aim, false, 0, 0, {0, 0, 0});
    start_ending_speech(world, 0);
    ending.actors[0].next_motion = 1;
}

// decomp: ending_state_beginner_end_init
static void beginner_end_init(World& world) {
    Ending& ending = world.ending;
    ending.next_state = 6;
    ending.timer = 360;
    EndingAim& aim = ending.aim;
    clear_aim(aim);
    aim.cuts += 1;
    aim.eye_mode = 1;
    aim.eye = {0, 20, -62};
    aim_at_actor(aim, false, 0, 0, {0, 0, 0});
    ending.actors[0].next_motion = 2;
}

// decomp: beginnerEndVoices, ending_state_beginner_end_main
static void beginner_end(World& world) {
    static constexpr int voices[4] = {0xB7, 0x102, 0x141, 0x18B};
    Ending& ending = world.ending;
    switch (ending.timer) {
    case 240:
        ending.actors[0].state = 4;
        break;
    case 279:
        ending_row(world, voices[ending.actors[0].monkey & 3]);
        break;
    default:
        break;
    }
    if (ending.timer != 0) {
        ending.timer -= 1;
    }
    if (ending.timer == 0) {
        ending.next_state = static_cast<std::uint8_t>(EndingState::end);
    }
}

static void run_state(World& world, const Stage& stage, const EndingMotions& motions) {
    Ending& ending = world.ending;
    switch (static_cast<int>(ending.state)) {
    case 0: state_start(world); break;
    case 1: beginner_intro_init(world); break;
    case 2: beginner_intro(world); break;
    case 3: beginner_dialogue_init(world); break;
    case 4:
        ending.aim.eye = beginner_bob(world);
        step_speech(world, EndingState::beginner_end);
        break;
    case 5: beginner_end_init(world); break;
    case 6: beginner_end(world); break;
    case 7: advanced_intro_init(world); break;
    case 8: advanced_intro(world, motions); break;
    case 9: advanced_dialogue_init(world); break;
    case 10: step_speech(world, EndingState::advanced_end); break;
    case 11: advanced_end_init(world); break;
    case 12: advanced_end(world, motions); break;
    case 13: expert_intro_init(world); break;
    case 14: expert_intro(world); break;
    case 15: expert_dialogue_init(world); break;
    case 16:
        expert_dialogue_eye(world);
        step_speech(world, EndingState::expert_fall_banana);
        break;
    case 17: expert_fall_banana_init(world); break;
    case 18: expert_fall_banana(world); break;
    case 19: expert_house_init(world); break;
    case 20: expert_house(world); break;
    case 21: expert_walk_in_init(world); break;
    case 22: expert_walk_in(world); break;
    case 23: expert_break_in_init(world); break;
    case 24: expert_break_in(world); break;
    case 25: expert_end_init(world); break;
    case 26: expert_end(world); break;
    case 27: expert_camera_init(world, false); break;
    case 28: expert_ape_camera(world); break;
    case 29: expert_camera_init(world, true); break;
    case 30: expert_gorilla_camera(world); break;
    case 31: ending.next_state = static_cast<std::uint8_t>(EndingState::done); break;
    default: break;
    }
    (void)stage;
}

// decomp: ending_main, then game.c submode_game_ending_main_func
void step_ending(World& world, const Stage& stage, const EndingMotions& motions) {
    Ending& ending = world.ending;
    // decomp: load_stage, ev_stage_init's reset_anim_groups, ev_stage_main: the ending stage's own parts where its
    // keyframes put them at its clock's 0, not the last floor's. The clock stands (no info event runs)
    if (ending.steps == 0) {
        world.groups = {};
        reset_groups(world, stage);
        reset_group_clocks(world, stage, 0);
        world.stage_time = 0;
        pose_groups(world, stage);
    }
    if (ending.next_state != no_state && ending.next_state <= static_cast<std::uint8_t>(EndingState::done)) {
        ending.state = static_cast<EndingState>(ending.next_state);
        ending.next_state = no_state;
    }
    run_state(world, stage, motions);
    step_ending_actors(world, stage);
    step_ending_gate(world);
    if (ending.flags & ending_flag_seconds) {
        ending.seconds += 1.0f / 60.0f;
    }
    EndingAim& aim = ending.aim;
    aim.eye = aim.eye + aim.eye_vel;
    aim.look = aim.look + aim.look_vel;
    animate_ending_actors(world, motions);
    ending.steps = static_cast<std::uint16_t>(ending.steps + 1);
    if (ending.state == EndingState::done && !leave_theatre(world)) {
        start_staff_roll(world); // decomp: SMD_GAME_ROLL_INIT
    }
}
