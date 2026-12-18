// Game 1's built-in replays under the attract loop's rankings (attract_replay.hpp).
#include "screens/attract_replay.hpp"

#include "disc/big_endian.hpp"
#include "disc/disc.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/game_data.hpp"
#include "view/view.hpp"
#include "world/step.hpp"

#include <algorithm>

static constexpr std::size_t replay_size = 0x6578; // sizeof(struct Replay)
static constexpr int ring_frames = 720;            // MAX_FRAMES
static constexpr std::uint16_t flag_goal = 1 << 0, flag_fallout = 1 << 1, flag_4 = 1 << 4,
                               flag_extra = 1 << 5, flag_master = 1 << 6, flag_bonus_clear = 1 << 7;
static constexpr std::uint32_t ball_in_goal = 1 << 12; // BALL_FLAG_GOAL
static constexpr int ready_steps = 120;               // submode_adv_game_ready_init_func's timer
static constexpr int fly_steps = 90;                  // camera_func_ready_init's

// decomp: rand (the ANSI one)
static int next_random(ReplayShelf& shelf) {
    shelf.random = shelf.random * 1103515245u + 12345u;
    return static_cast<int>(shelf.random >> 16 & 0x7FFF);
}

static float random_float(ReplayShelf& shelf) {
    return static_cast<float>(next_random(shelf)) / 32767.0f; // RAND_FLOAT
}

static BuiltinReplay read_replay(std::span<const std::uint8_t> file, std::size_t at) {
    BuiltinReplay replay;
    replay.flags = be16(file, at);
    replay.stage = be8(file, at + 2);
    replay.difficulty = std::min<int>(be8(file, at + 3), 2);
    replay.floor = be8(file, at + 4);
    replay.monkey = be8(file, at + 5) % 4;
    for (int i = 0; i < 4; ++i) {
        replay.player[i] = static_cast<char>(be8(file, at + 6 + static_cast<std::size_t>(i)));
    }
    replay.grade = be_float(file, at + 0xC);
    replay.stage_clock = static_cast<std::int32_t>(be32(file, at + 0x30));
    replay.clock_ahead = static_cast<std::int16_t>(be16(file, at + 0x18)) - static_cast<std::int16_t>(be16(file, at + 0x1A));
    replay.clock_at_goal = static_cast<std::int16_t>(be16(file, at + 0x1C));
    replay.goal = static_cast<std::int16_t>(be16(file, at + 0x1E));
    replay.goal_group = static_cast<std::int16_t>(be16(file, at + 0x20));
    const int newest = static_cast<std::int16_t>(be16(file, at + 0x34));
    const int time = std::clamp<int>(static_cast<std::int16_t>(be16(file, at + 0x36)), 0, ring_frames);
    replay.frames.resize(static_cast<std::size_t>(time));
    for (int t = 0; t < time; ++t) {
        int index = (newest - 1 - t) % ring_frames;
        index += index < 0 ? ring_frames : 0;
        const std::size_t ball = at + 0x38 + static_cast<std::size_t>(index) * 0x20;
        const std::size_t tilt = at + 0x38 + ring_frames * 0x20 + static_cast<std::size_t>(index) * 4;
        ReplayFrame& frame = replay.frames[static_cast<std::size_t>(t)];
        frame.pos = {be_float(file, ball), be_float(file, ball + 4), be_float(file, ball + 8)};
        frame.rot = {static_cast<Angle>(be16(file, ball + 0xC)), static_cast<Angle>(be16(file, ball + 0xE)),
                     static_cast<Angle>(be16(file, ball + 0x10))};
        frame.flags = be32(file, ball + 0x18);
        frame.tilt_x = static_cast<Angle>(be16(file, tilt));
        frame.tilt_z = static_cast<Angle>(be16(file, tilt + 2));
    }
    return replay;
}

// decomp: recplay_get_time
static float replay_time(const BuiltinReplay& replay) {
    return replay.frames.empty() ? 0.0f : static_cast<float>(replay.frames.size() - 1);
}

// decomp: recplay_get_ball_frame, recplay_get_world_frame: between two frames by `time` left
static ReplayFrame frame_at(const BuiltinReplay& replay, float time) {
    if (replay.frames.empty()) {
        return {};
    }
    if (time < 0) {
        return replay.frames.front();
    }
    if (replay_time(replay) <= time) {
        return replay.frames.back();
    }
    const int whole = static_cast<int>(time);
    const float part = time - static_cast<float>(whole);
    const float rest = 1.0f - part;
    const ReplayFrame& a = replay.frames[static_cast<std::size_t>(whole)];
    const ReplayFrame& b = replay.frames[static_cast<std::size_t>(whole + 1)];
    const auto mix = [&](Angle x, Angle y) {
        return static_cast<Angle>(static_cast<int>(static_cast<float>(x) * rest + static_cast<float>(y) * part));
    };
    ReplayFrame out = a;
    out.pos = a.pos * rest + b.pos * part;
    out.rot = {mix(a.rot.x, b.rot.x), mix(a.rot.y, b.rot.y), mix(a.rot.z, b.rot.z)};
    out.tilt_x = mix(a.tilt_x, b.tilt_x);
    out.tilt_z = mix(a.tilt_z, b.tilt_z);
    return out;
}

// decomp: calc_replay_grade_adjustment: fewer of a floor already kept is better
static float grade_adjustment(const ReplayShelf& shelf, const BuiltinReplay& replay) {
    const auto floor_of = [](const BuiltinReplay& r) {
        return r.floor - 1 + ((r.flags & flag_master) ? 60 : (r.flags & flag_extra) ? 50 : 0);
    };
    const int floor = floor_of(replay);
    int same = 0, same_ten = 0;
    for (const BuiltinReplay& other : shelf.slots) {
        if (other.grade != 0 && other.difficulty == replay.difficulty) {
            same += floor_of(other) == floor ? 1 : 0;
            same_ten += floor_of(other) / 10 == floor / 10 ? 1 : 0;
        }
    }
    const float value = static_cast<float>(same + 0.2 * same_ten);
    return value > 0 ? 1.0f / value : 1.0f;
}

int replay_slots(const ReplayShelf& shelf) {
    return shelf.game == Game::two ? 13 : 7;
}

int next_replay_random(ReplayShelf& shelf) {
    return next_random(shelf);
}

// decomp: recplay_find_new_index
int new_replay_index(const ReplayShelf& shelf) {
    int index = 0;
    float least = shelf.slots[0].grade;
    for (int i = 0; i < replay_slots(shelf) - 1; ++i) {
        const BuiltinReplay& replay = shelf.slots[static_cast<std::size_t>(i)];
        if (replay.grade == 0) {
            return i;
        }
        const float grade = replay.grade * grade_adjustment(shelf, replay);
        if (grade < least) {
            index = i;
            least = grade;
        }
    }
    return index;
}

// decomp: u_get_highest_grade_replay, and the copy into the seventh (game 2's thirteenth)
void best_replay_to_last(ReplayShelf& shelf) {
    const int last = replay_slots(shelf) - 1;
    int best = -1;
    float most = -1;
    for (int i = 0; i < last; ++i) {
        const BuiltinReplay& replay = shelf.slots[static_cast<std::size_t>(i)];
        if ((replay.flags & flag_goal) && (replay.flags & flag_4) && replay.grade > most) {
            best = i;
            most = replay.grade;
        }
    }
    if (best >= 0) {
        shelf.slots[static_cast<std::size_t>(last)] = std::move(shelf.slots[static_cast<std::size_t>(best)]);
        shelf.slots[static_cast<std::size_t>(best)] = {};
    }
}

void load_builtin_replays(ReplayShelf& shelf, const Disc& disc) {
    std::vector<std::uint8_t> file;
    std::string error;
    // decomp: recplay_init: recdata.bin fills the slots, the folder's files are listed
    if (!shelf.read) {
        shelf.read = true;
        for (const DiscFile& entry : disc.files) {
            if (entry.path.find("recdata/") != std::string::npos) {
                shelf.files.push_back(entry.path);
            }
            if (entry.path.ends_with("recdata/recdata.bin") && disc_read(disc, entry.path, file, error)) {
                for (std::size_t i = 0; i < shelf.slots.size(); ++i) {
                    shelf.slots[i] = read_replay(file, i * replay_size);
                }
                best_replay_to_last(shelf);
            }
        }
    }
    if (shelf.files.empty()) {
        return;
    }
    // 1 to 6 of a random file. decomp: recplay_load_builtin_replays
    const int count = next_random(shelf) % 6 + 1;
    const std::string& name = shelf.files[static_cast<std::size_t>(next_random(shelf)) % shelf.files.size()];
    if (!disc_read(disc, name, file, error)) {
        return;
    }
    for (int i = 0; i < count; ++i) {
        BuiltinReplay replay = read_replay(file, static_cast<std::size_t>(i) * replay_size);
        if (replay.grade != 0 && replay.stage != 0) {
            shelf.slots[static_cast<std::size_t>(new_replay_index(shelf))] = std::move(replay);
        }
    }
    best_replay_to_last(shelf);
    for (BuiltinReplay& replay : shelf.slots) {
        replay.grade *= 0.92f; // the player's own come first
    }
}

// game 2's never picked: flag 0x200
static std::uint16_t skipped(const ReplayShelf& shelf) {
    return shelf.game == Game::two ? 0x200 : 0;
}

// one that reached the goal, the next after the last. decomp: u_choose_some_replay_index_1
static int choose_first(ReplayShelf& shelf) {
    const auto fits = [&](int i) {
        const std::uint16_t flags = shelf.slots[static_cast<std::size_t>(i)].flags;
        return !(flags & skipped(shelf)) && (flags & flag_4) && (flags & flag_goal);
    };
    const int count = replay_slots(shelf);
    int i = shelf.other + 1;
    for (; i < count && !fits(i); ++i) {
    }
    if (i >= count) {
        for (i = 0; i < shelf.other && !fits(i); ++i) {
        }
    }
    shelf.other = i;
    return i;
}

// one of five seconds or more that ended. decomp: u_choose_some_replay_index_2
static int choose_next(ReplayShelf& shelf) {
    const auto fits = [&](int i) {
        const BuiltinReplay& replay = shelf.slots[static_cast<std::size_t>(i)];
        return i != shelf.other && !(replay.flags & skipped(shelf)) && replay_time(replay) >= 300 &&
               (replay.flags & (flag_goal | flag_fallout | flag_bonus_clear));
    };
    const int count = replay_slots(shelf);
    int i = shelf.current + 1;
    for (; i < count && !fits(i); ++i) {
    }
    if (i >= count) {
        for (i = 0; i <= shelf.current && !fits(i); ++i) {
        }
        if (i > shelf.current) {
            i = shelf.other;
        }
    }
    shelf.current = i;
    shelf.pending = true;
    return i;
}

// decomp: adv_take_replay_index
static int take_next(ReplayShelf& shelf) {
    const int index = shelf.pending ? shelf.current : choose_next(shelf);
    shelf.pending = false;
    return index;
}

static Ball& the_ball(World& world) {
    return world.balls[0];
}

// a fresh stage for it: its groups, bananas and the ball
static bool set_stage(AttractReplay& replay, const BuiltinReplay& recorded, GameData& data) {
    const Stage* stage = find_stage(data, recorded.game, recorded.stage);
    if (!stage) {
        return false;
    }
    World& world = *replay.world;
    world.screen = Screen::stage;
    world.game = recorded.game;
    world.stage = static_cast<std::uint16_t>(recorded.stage);
    world.players[0].here = 1;
    world.players[0].monkey = static_cast<std::uint8_t>(recorded.monkey);
    start_stage(world, *stage);
    world.phase = StagePhase::play; // the view's own fly-in is the game's, not this one's
    world.ready_steps = 0;
    world.players[0].phase = PlayerPhase::play;
    return true;
}

// the time left as it was then. decomp: recplay_get_info_timer
static void set_clock(World& world, const BuiltinReplay& recorded, float time) {
    float clock = time + static_cast<float>(recorded.clock_ahead);
    if ((recorded.flags & flag_goal) && clock < static_cast<float>(recorded.clock_at_goal)) {
        clock = static_cast<float>(recorded.clock_at_goal);
    }
    world.clock = static_cast<std::int32_t>(clock);
}

// decomp: ball_func_replay_main: a step on and the ball where it was then
static void follow_frames(AttractReplay& replay, const BuiltinReplay& recorded, const Stage& stage) {
    World& world = *replay.world;
    Ball& ball = the_ball(world);
    replay.time -= 1;
    const ReplayFrame frame = frame_at(recorded, replay.time);
    ball.prev_pos = ball.pos;
    ball.prev_transform = ball.transform;
    ball.pos = frame.pos;
    ball.vel = ball.pos - ball.prev_pos;
    ball.rot = frame.rot;
    ball.transform = translation(ball.pos);
    rotate_y(ball.transform, ball.rot.y);
    rotate_x(ball.transform, ball.rot.x);
    rotate_z(ball.transform, ball.rot.z);
    ball.steps += 1;
    const bool in_goal = (frame.flags & ball_in_goal) != 0;
    ball.state_steps = in_goal && ball.state == BallState::goal ? static_cast<std::uint16_t>(ball.state_steps + 1) : 0;
    ball.state = in_goal ? BallState::goal : BallState::play;
    if (replay.time <= 0) {
        replay.playing = false; // BALL_STATE_4: it stays
    }
    set_clock(world, recorded, replay.time);
    step_monkey(world, stage, ball);
    // the bananas it rolls through go, as in play
    Ball touching = ball;
    collide_stage_things(world, stage, touching);
}

// decomp: world_sub_9 (the recorded lean), world_sub_7 (flat), eased a quarter a step
static void lean(AttractReplay& replay, const BuiltinReplay& recorded) {
    Player& player = replay.world->players[0];
    const ReplayFrame frame = frame_at(recorded, replay.time);
    const int x = replay.level ? 0 : frame.tilt_x;
    const int z = replay.level ? 0 : frame.tilt_z;
    player.tilt_x = static_cast<Angle>(player.tilt_x + ((x - player.tilt_x) >> 2));
    player.tilt_z = static_cast<Angle>(player.tilt_z + ((z - player.tilt_z) >> 2));
}

// decomp: get_curr_stage_fly_in_position, camera_func_ready_init
static void start_fly_in(AttractReplay& replay, const StageView& view, const Stage& stage) {
    Vec3 centre = view.middle;
    float radius = std::max(view.radius, 31.25f);
    if (stage.id == 4 || stage.id == 14) {
        centre = {0, 0, 0};
        radius = 50;
    } else if (stage.id == 144) {
        centre = {0, 0, 0};
        radius = 31.25f;
    }
    replay.fly_look_from = centre;
    replay.fly_back = replay.fly_up = static_cast<float>(radius * 0.8);
    Mtx m = translation(centre);
    rotate_y(m, stage.start_rot.y);
    Vec3 to = centre - transform_point(m, {0, replay.fly_up, replay.fly_back});
    replay.fly_yaw_from = static_cast<Angle>(arc_tangent(to.x, to.z) - 32768);
    replay.fly_pitch_from = arc_tangent(to.y, square_root(sum_of_squares(to.x, to.z)));
    replay.fly_look_to = stage.start + Vec3{0, 0.5f, 0};
    m = translation(replay.fly_look_to);
    rotate_y(m, stage.start_rot.y);
    to = replay.fly_look_to - transform_point(m, {0, 1, 3});
    replay.fly_yaw_to = static_cast<Angle>(arc_tangent(to.x, to.z) - 32768) + 0x10000;
    replay.fly_pitch_to = arc_tangent(to.y, square_root(sum_of_squares(to.x, to.z)));
    replay.fly_steps = fly_steps;
}

// decomp: camera_func_ready_main: once round the stage and down behind the start
static void fly_in(AttractReplay& replay, PlayCamera& camera) {
    replay.fly_steps = std::max(replay.fly_steps - 1, 0);
    float t = static_cast<float>(replay.fly_steps) / fly_steps;
    t = static_cast<float>((3.0 + -2.0 * t) * (t * t));
    const float rest = 1.0f - t;
    camera.state = CameraState::look;
    camera.look_at = replay.fly_look_to * rest + replay.fly_look_from * t;
    camera.rot.x = static_cast<Angle>(replay.fly_pitch_from +
                                      static_cast<int>(static_cast<Angle>(replay.fly_pitch_to - replay.fly_pitch_from) * rest));
    camera.rot.y = static_cast<Angle>(replay.fly_yaw_from +
                                      static_cast<int>(static_cast<float>(replay.fly_yaw_to - replay.fly_yaw_from) * rest));
    camera.rot.z = 0;
    Mtx m = translation(camera.look_at);
    rotate_y(m, camera.rot.y);
    camera.eye = transform_point(m, {0, rest + replay.fly_up * t, rest * 3 + replay.fly_back * t});
}

// decomp: camera_func_5: from a little off where the ball was, drifting towards where it will be
static void start_drift(AttractReplay& replay, ReplayShelf& shelf, const BuiltinReplay& recorded, PlayCamera& camera,
                        const Ball& ball) {
    camera = {};
    camera.state = CameraState::fall_out;
    Mtx m = identity();
    rotate_y(m, next_random(shelf));
    Vec3 off = transform_vector(m, {3, 3, 3});
    const float when = static_cast<float>((0.75 + 0.25 * random_float(shelf)) * replay.time);
    camera.eye = frame_at(recorded, when).pos + off;
    const Vec3 end = frame_at(recorded, 0).pos;
    off = camera.eye - end;
    const float high = off.y;
    if (high / length(off) > 0.96592582630000001) {
        off.y = 0;
        normalize(off);
        off = off * static_cast<float>(0.25881904509999998 * high);
        camera.eye.x = end.x + off.x;
        camera.eye.z = end.z + off.z;
    }
    const float ahead = std::min(replay.time, 60.0f);
    const Vec3 later = frame_at(recorded, replay.time - ahead).pos;
    camera.eye_vel = (later - ball.pos) * static_cast<float>(1.0 / ahead);
    camera.look_at = ball.pos;
}

// decomp: camera_func_fallout_replay
static void drift(PlayCamera& camera, const Ball& ball) {
    camera.eye_vel = {static_cast<float>(camera.eye_vel.x * 0.97), static_cast<float>(camera.eye_vel.y * 0.955),
                      static_cast<float>(camera.eye_vel.z * 0.97)};
    camera.eye = camera.eye + camera.eye_vel;
    const Vec3 to = ball.pos - camera.look_at;
    camera.look_at = camera.look_at + Vec3{static_cast<float>(0.15 * to.x), static_cast<float>(0.15 * to.y),
                                           static_cast<float>(0.15 * to.z)};
    face(camera, camera.look_at - camera.eye);
}

// decomp: camera_func_46: from where the ball was a while before, chasing it along its path
static void start_chase(AttractReplay& replay, ReplayShelf& shelf, const BuiltinReplay& recorded, PlayCamera& camera,
                        const Ball& ball) {
    camera = {};
    camera.state = CameraState::fall_out;
    if (replay.time > 180.0f) {
        replay.chase_time = static_cast<float>(replay.time - (random_float(shelf) * 1.5 + 0.5) * 60.0);
    } else {
        replay.chase_time = static_cast<float>(replay.time * (random_float(shelf) * 0.5 + 0.5));
    }
    replay.chase_height = static_cast<float>(random_float(shelf) * 2.0 + 0.3);
    replay.chase_rate = static_cast<float>(replay.chase_time * (random_float(shelf) * 0.5 + 0.2));
    replay.chase_rate = (replay.chase_rate - replay.chase_time) / replay.time;
    camera.eye = frame_at(recorded, replay.chase_time).pos;
    replay.chase_side = {0, 0, 0};
    camera.look_at = ball.pos;
}

// decomp: camera_func_47
static void chase(AttractReplay& replay, const BuiltinReplay& recorded, PlayCamera& camera, const Ball& ball) {
    replay.chase_time += replay.chase_rate;
    const Vec3 ghost = frame_at(recorded, replay.chase_time).pos;
    const float near = std::max(static_cast<float>(2.0 - length(ball.pos - camera.eye) * 0.125), 0.0f);
    Vec3 side = {ball.vel.z, 0, ball.vel.x};
    Vec3 away = {camera.eye.x - ball.pos.x, 0, camera.eye.z - ball.pos.z};
    normalize(side);
    normalize(away);
    if (side.x * away.x + side.z * away.z < -0.1) {
        side = {-side.x, 0, -side.z};
    }
    if (side.x == 0 && side.z == 0) {
        side = {away.x, 0, away.z};
    }
    side = side * static_cast<float>(replay.chase_height * 2.0 * near);
    replay.chase_side.x = static_cast<float>(replay.chase_side.x + (side.x - replay.chase_side.x) * 0.05);
    replay.chase_side.z = static_cast<float>(replay.chase_side.z + (side.z - replay.chase_side.z) * 0.05);
    camera.eye_vel = {static_cast<float>((ghost.x + replay.chase_side.x - camera.eye.x) * 0.1),
                      static_cast<float>((ghost.y + replay.chase_height - camera.eye.y) * 0.1),
                      static_cast<float>((ghost.z + replay.chase_side.z - camera.eye.z) * 0.1)};
    camera.eye = camera.eye + camera.eye_vel;
    const Vec3 ahead = {static_cast<float>(ball.pos.x + 6.0 * ball.vel.x - camera.look_at.x),
                        static_cast<float>(ball.pos.y + 6.0 * ball.vel.y - camera.look_at.y),
                        static_cast<float>(ball.pos.z + 6.0 * ball.vel.z - camera.look_at.z)};
    camera.look_at = camera.look_at + Vec3{static_cast<float>(ahead.x * 0.1), static_cast<float>(ahead.y * 0.1),
                                           static_cast<float>(ahead.z * 0.1)};
    face(camera, camera.look_at - camera.eye);
    if (replay.time < 60.0f) {
        replay.camera = ReplayCamera::goal;
    }
}

// a camera at random, not the last one. decomp: camera_func_44
static void pick_camera(AttractReplay& replay, ReplayShelf& shelf, const BuiltinReplay& recorded, const Stage& stage,
                        const World& world, PlayCamera& camera, const Ball& ball) {
    int picks[5];
    int count = 0;
    picks[count++] = 5;
    const float whole = replay_time(recorded);
    if ((recorded.flags & flag_goal) && replay.time > whole - 240.0f) {
        picks[count++] = 16;
    }
    const Vec3 now = frame_at(recorded, replay.time).pos;
    if (length(now - frame_at(recorded, 0).pos) < 16.0f) {
        picks[count++] = 7;
    }
    if (length(now - frame_at(recorded, replay.time - 60.0f).pos) > 1.0f && replay.time > 240.0f) {
        picks[count++] = 46;
    }
    picks[count++] = 48;
    int index = next_random(shelf) % count;
    if (picks[index] == replay.last_pick) {
        index = (index + 1) % count;
    }
    replay.last_pick = picks[index];
    replay.camera_steps = 0;
    if (replay.last_pick == 46) {
        replay.camera = ReplayCamera::chase;
        start_chase(replay, shelf, recorded, camera, ball);
        chase(replay, recorded, camera, ball);
    } else if (replay.last_pick == 48) {
        start_fixed_eye(replay, shelf, recorded, stage, world, camera, ball);
    } else {
        replay.camera = ReplayCamera::drift;
        start_drift(replay, shelf, recorded, camera, ball);
        drift(camera, ball);
    }
}

// the world to the view, with camera 48's zoom and game 2's focus blur
static void show_replay(View& view, GameData& data, const World& world, AttractReplay& replay, ReplayShelf& shelf) {
    if (world.game == Game::two) {
        const bool fixed = replay.camera == ReplayCamera::fixed;
        step_replay_focus(replay.focus, shelf, fixed, fixed ? replay.eye.fov : 0x2AAA, world.players[0].camera);
    }
    view_step(view, data, world);
    if (replay.camera == ReplayCamera::fixed) {
        view.replay_zoom = static_cast<float>(replay.eye.fov) / 0x2AAA;
    }
    if (world.game == Game::two && !replay.focus.off && replay.focus.blur > 0) {
        view.replay_blur = std::min(replay.focus.blur, 5.0f);
    }
}

// the first replay's minimap: open from READY, closed at the goal or the time out, and for the rest.
// decomp: submode_adv_game_ready_main_func, submode_adv_game_play_main_func
static void step_replay_minimap(const AttractReplay& replay, View& view, const Stage& stage, const World& world,
                                int ranking) {
    const bool two = world.game == Game::two;
    const bool ended = replay.goal || replay.play < 0 || ranking > 0;
    step_minimap(two ? view.minimap : view.minimap1, two ? view.stage2.base : view.stage, stage, world, 0, ended,
                 false, MinimapOpens::at_once);
}

// a new camera when this one has lost the ball or run long. decomp: camera_func_demo
static bool camera_tired(const AttractReplay& replay, ReplayShelf& shelf, const BuiltinReplay& recorded,
                         const PlayCamera& camera, const Ball& ball) {
    const int steps = replay.camera_steps;
    bool tired = false;
    if (replay.camera == ReplayCamera::chase && !(steps & 0x1F)) {
        tired = length(ball.pos - frame_at(recorded, replay.time - 60.0f).pos) < 0.5f; // it stopped
    }
    if (replay.camera == ReplayCamera::chase || replay.camera == ReplayCamera::drift) {
        tired = tired || (steps > 120 && !(steps & 0x3F) && length(ball.pos - camera.eye) > 16.0f) || steps > 360;
    }
    if (replay.camera == ReplayCamera::fixed) {
        tired = steps > 240 && !(steps & 0x1F) && (next_replay_random(shelf) & 1);
    }
    return tired && replay.playing;
}

bool start_attract_replay(AttractReplay& replay, ReplayShelf& shelf, GameData& data) {
    if (shelf.game == Game::two) {
        load_builtin_replays2(shelf, data.discs[static_cast<int>(Game::two)]);
    } else {
        load_builtin_replays(shelf, data.discs[static_cast<int>(Game::one)]);
    }
    shelf.pending = false;
    const int slot = choose_first(shelf);
    if (slot < 0 || slot >= replay_slots(shelf) || shelf.slots[static_cast<std::size_t>(slot)].frames.empty()) {
        return false;
    }
    replay = {};
    replay.slot = slot;
    replay.world = std::make_unique<World>();
    if (!set_stage(replay, shelf.slots[static_cast<std::size_t>(slot)], data)) {
        replay.world.reset();
        return false;
    }
    replay.time = replay_time(shelf.slots[static_cast<std::size_t>(slot)]);
    set_clock(*replay.world, shelf.slots[static_cast<std::size_t>(slot)], replay.time);
    replay.ready = ready_steps;
    replay.fly_steps = -1;
    replay.since_ready = 0; // hud_show_ready_banner
    return true;
}

// the next replay, while the rankings come and go. decomp: submode_adv_ranking_main_func
static void next_replay(AttractReplay& replay, ReplayShelf& shelf, GameData& data, int ranking) {
    replay.slot = take_next(shelf);
    const BuiltinReplay& recorded = shelf.slots[static_cast<std::size_t>(replay.slot)];
    replay.hold = 0x96;
    if (recorded.frames.empty() || !set_stage(replay, recorded, data)) {
        return;
    }
    float time = replay_time(recorded);
    if (recorded.flags & flag_4) {
        time -= 30;
    }
    if (time > static_cast<float>(ranking) - 120.0f) {
        time = static_cast<float>(static_cast<int>(static_cast<float>(ranking) - 120.0f));
    } else if (time > static_cast<float>(ranking) * 0.5f) {
        time = static_cast<float>(static_cast<int>(static_cast<float>(ranking) * 0.5f));
    }
    replay.time = time;
    replay.level = true;
    replay.playing = true;
    World& world = *replay.world;
    world.stage_time = recorded.stage_clock - static_cast<int>(time);
    // decomp: ball_func_replay_init: where it was, then a step on; then the camera
    const ReplayFrame frame = frame_at(recorded, time);
    Ball& ball = the_ball(world);
    ball.pos = frame.pos;
    ball.state = BallState::play;
    const Stage* stage = find_stage(data, recorded.game, recorded.stage);
    if (!stage) {
        return;
    }
    follow_frames(replay, recorded, *stage);
    pick_camera(replay, shelf, recorded, *stage, world, world.players[0].camera, ball);
    choose_next(shelf); // decomp: the next one's preload_stage_files
}

bool step_attract_replay(AttractReplay& replay, ReplayShelf& shelf, GameData& data, View& view, int ranking) {
    if (!replay.world || replay.slot < 0) {
        return ranking == 0;
    }
    World& world = *replay.world;
    const BuiltinReplay& recorded = shelf.slots[static_cast<std::size_t>(replay.slot)];
    const Stage* stage = find_stage(data, world.game, world.started_stage);
    if (!stage) {
        return ranking == 0;
    }
    world.cue_count = 0;
    world.tick += 1; // the stage's world goes on: a still clock is a paused game to its parts
    Ball& ball = the_ball(world);
    PlayCamera& camera = world.players[0].camera;
    bool done = false;

    // READY: the camera flies in and the ball drops, once the stage is up
    if (replay.ready > 0) {
        const StageView& stage_view = world.game == Game::two ? view.stage2.base : view.stage;
        if (stage_view.stage != stage->id) {
            show_replay(view, data, world, replay, shelf);
            return false;
        }
        if (replay.fly_steps < 0) {
            start_fly_in(replay, stage_view, *stage);
        }
        step_replay_minimap(replay, view, *stage, world, ranking);
        fly_in(replay, camera);
        if (replay.ready <= drop_in_steps) {
            // decomp: ball state 3 at 24: it falls onto the start
            const float left = static_cast<float>(replay.ready - 1);
            ball.state = BallState::drop_in;
            ball.prev_pos = ball.pos;
            ball.pos = stage->start;
            ball.pos.y = static_cast<float>(ball.pos.y + ball_gravity * double{left} * left * 0.5);
            ball.transform = translation(ball.pos);
            step_monkey(world, *stage, ball);
        }
        step_groups(world, *stage);
        replay.ready -= 1;
        replay.since_ready += 1;
        if (replay.ready == 0) {
            // GO: the ball follows the frames. decomp: submode_adv_game_play_init_func
            choose_next(shelf); // its preload
            replay.time = replay_time(recorded);
            replay.play = static_cast<int>(replay.time + 30.0f);
            replay.playing = true;
            replay.since_go = 0;
            replay.camera = ReplayCamera::follow;
            world.stage_time = recorded.stage_clock - static_cast<int>(replay.time);
            ball.pos = frame_at(recorded, replay.time).pos;
            ball.state = BallState::play;
            follow_frames(replay, recorded, *stage);
            start_camera(camera, *stage, ball.pos);
        }
        show_replay(view, data, world, replay, shelf);
        return false;
    }

    // the ball, the lean, the stage
    if (replay.playing) {
        follow_frames(replay, recorded, *stage);
    }
    lean(replay, recorded);
    step_groups(world, *stage);
    replay.since_go += replay.since_go >= 0 ? 1 : 0;

    // the first's goal, or its time out: the rankings. decomp: submode_adv_game_play_main_func
    if (ranking == 0) {
        if (ball.state == BallState::goal && !replay.goal) {
            replay.goal = true;
            replay.hold = 0xB4;
            replay.level = true; // worldInfo state 6
            replay.camera = ReplayCamera::goal;
            done = true;
        }
        replay.play -= 1;
        done = done || replay.play < 0;
    } else {
        if (ranking == 1620 || ranking == 720) {
            replay.hold = 0xB4; // init_ranking_screen's
        }
        replay.hold -= replay.playing ? 0 : 1;
        const bool goal_replay = (recorded.flags & flag_goal) != 0;
        if (replay.hold < 0 && !replay.playing && ((ranking & 0x1F) == 0 || !goal_replay) && ranking > 180) {
            next_replay(replay, shelf, data, ranking);
            show_replay(view, data, world, replay, shelf);
            return false;
        }
    }

    switch (replay.camera) {
    case ReplayCamera::ready:
        break;
    case ReplayCamera::follow:
        if (camera.state == CameraState::start) {
            camera.state = CameraState::play;
        }
        if (world.game == Game::two) {
            follow_ball2(camera, *stage, ball, no_steer); // camera_func_75, 76
        } else {
            follow_ball(camera, ball, 60, 6144);
        }
        break;
    case ReplayCamera::goal:
        watch_goal(camera, ball);
        break;
    case ReplayCamera::drift:
        drift(camera, ball);
        break;
    case ReplayCamera::chase:
        chase(replay, recorded, camera, ball);
        break;
    case ReplayCamera::fixed:
        follow_fixed_eye(replay.eye, world, camera, ball);
        break;
    }
    replay.camera_steps += 1;
    if (camera_tired(replay, shelf, recorded, camera, ball)) {
        pick_camera(replay, shelf, recorded, *stage, world, camera, ball);
    }
    step_replay_minimap(replay, view, *stage, world, ranking);
    show_replay(view, data, world, replay, shelf);
    return done;
}
