#pragma once
// The parts of a step, in the order step_world runs them: the original's event order.
#include "stage/stage.hpp"
#include "world/collide.hpp"
#include "world/world.hpp"

struct BallBody;

// stage_start.cpp: the countdown, dropping in, retrying
void start_stage(World& world, const Stage& stage);
void step_start(World& world, const Stage& stage);

// party.cpp: who is here, who leads, the rules
void step_commands(World& world, const Inputs& inputs);
void leave_world(World& world, int player);
// watch.cpp: a player watches, or asks to play again; those who asked play from the next stage,
// round or hole (round_mark changes with each)
void watch_command(World& world, int player, bool watch);
std::uint32_t round_mark(const World& world);
void release_watchers(World& world, std::uint32_t mark_before);

// turn_clock.cpp: the player whose turn it is does nothing for idle_wait_steps, a countdown comes up,
// and when it runs out the game plays the turn for them
inline constexpr int idle_wait_steps = 60 * 20;
inline constexpr int idle_countdown_steps = 300; // Monkey Bowling's aim countdown's
// counts while `on_them`; any input from them, or it not being their turn, starts it again. True
// once the countdown has run out, and for as long as they still do nothing. Call it before the
// player's input is used, and before anything puts a pad of its own in its place
bool count_idle_turn(World& world, int player, bool on_them);
// someone else in the party plays, so a turn `player` doesn't take holds them up (alone, the originals' wait)
bool others_in_party(const World& world, int player);
// the countdown's number to show, 5 to 1, or 0 for none
// the leader has done nothing for that long where only their A goes on, and others are in the party
bool leader_away(World& world);
int idle_turn_countdown(const World& world, int player);
// leaving the games with turns: nobody's clock runs on into the next
void clear_idle_turns(World& world);

// menu.cpp
void step_menu(World& world);
// from a game, to where the menus were
// what holds up the stage from now on (stage_end.cpp)
void set_end(World& world, StageEnd end);
// alone, how long a fall holds the try up (stage_end.cpp)
int fall_out_length(const World& world);
void go_to_menu(World& world);
void open_menu(World& world, MenuPage page, int cursor);
// the leader points at an item or takes it
void pick_item(World& world, int item, bool take);
int menu_count(const World& world, MenuPage page);
// false for one that isn't there to play yet
bool menu_ready(MenuPage page, int item);
// whether taking the item starts a game (Story's board aside)
bool menu_starts_play(const World& world, MenuPage page, int item);
// how long the item being taken takes, all told (accept_steps counts down from it)
int menu_take_steps(const World& world);

// bump.cpp
void step_bumps(World& world);

// groups.cpp: the moving parts of the stage
void reset_groups(World& world, const Stage& stage);
// game 1's moving parts posed at world.stage_time, the clock left as it is (groups.cpp)
void pose_groups(World& world, const Stage& stage);
void step_groups(World& world, const Stage& stage);
// where a motion has a group at a time
void pose_group(const AnimGroup& group, float seconds, GroupPose& pose);

// groups2.cpp: game 2's, each on its own clock
void reset_group_clocks(World& world, const Stage& stage, int steps);
void step_groups2(World& world, const Stage& stage);
void push_seesaws(World& world, const Stage& stage, const BallBody& body);

// switches.cpp
void reset_switches(World& world);
void step_switches(World& world, const Stage& stage);
void collide_switches(World& world, const Stage& stage);

// wormhole.cpp: takes the ball through one if it has just rolled into it
void check_wormholes(World& world, const Stage& stage, Ball& ball);

// tilt.cpp: the stick to the way down
void step_tilt(World& world, const Stage& stage, int player);

// ball.cpp
// gets a ball falling, to reach the start in so many steps
void start_drop(Ball& ball, const Stage& stage, int steps);
void step_ball(World& world, const Stage& stage, Ball& ball);
// the attract loop's how-to's: full gravity rolling towards the camera too
void step_how_to_ball(World& world, const Stage& stage, Ball& ball);
// its parts, for the games that move a ball in their own way
void roll_ball(World& world, const Stage& stage, Ball& ball); // all of them
void spin_ball(const World& world, Ball& ball, const BallBody& body);
void turn_ball(Ball& ball); // by its spin
Vec3 carried(const World& world, const Ball& ball, const BallBody& body);

// things.cpp: bananas, bumpers and jamabars
void step_things(World& world, const Stage& stage);
// one ball against the bumpers, jamabars and bananas; true if it hit a bumper
bool collide_stage_things(World& world, const Stage& stage, Ball& ball);
// the way things that hang and slide fall: everyone's tilts together
Vec3 shared_down(const World& world);
inline bool banana_taken(const World& world, int index) {
    return index >= max_bananas || (world.bananas_taken[index / 32] >> index % 32 & 1) != 0;
}

// stage_end.cpp: from the last floor to the next, falls, the course's end
void step_stage_end(World& world);
void next_floor(World& world);
// the course goes on to an ending, Extra or the results after this floor's goal
bool last_floor(const World& world);
// where a finished course goes on to, Course::none for nowhere
Course extra_course(const CourseRun& run);

// extra_intro.cpp: 600 steps before Extra or Master
inline constexpr int extra_intro_steps = 600;
inline constexpr int extra_intro_skip_to = 540; // the leader's A: the last second, fading out
// which of the monkey's speeches: game 1's three; game 2's Extra and Master Extra say the same
enum class ExtraSpeech : std::uint8_t { extra, expert, master, master_extra };
void start_extra_intro(World& world);
void step_extra_intro(World& world, const Stage& stage);
// how far along it is in steps, a skip counted as a jump to extra_intro_skip_to; end_steps is the
// steps really taken
int extra_intro_at(const World& world);
ExtraSpeech extra_intro_speech(const World& world);
// ending.cpp: game 1's ending, on its own stage, after a course
struct EndingMotions;
void start_ending(World& world);
void step_ending(World& world, const Stage& stage, const EndingMotions& motions);

// goal.cpp: goals, falling out, the clock
void step_goals(World& world, const Stage& stage);
bool fell_out(const World& world, const Stage& stage, const Ball& ball);
// a square stood up at `at`, twice `half` across, against the path of a step
bool path_crosses(Vec3 pos, Vec3 prev_pos, Vec3 at, Angles rot, float half);

// camera.cpp
void step_camera(World& world, const Stage& stage, int player);
// decomp: camera_face_direction
void face(PlayCamera& camera, Vec3 direction);
// camera2.cpp: game 2's
void start_camera2(PlayCamera& camera, const Stage& stage, Vec3 pos);
// `steer`: the yaw its player turns it to (ours), or no_steer
inline constexpr int no_steer = 0x10000;
void follow_ball2(PlayCamera& camera, const Stage& stage, const Ball& ball, int steer);
// behind a ball at `pos`, the way the stage starts
void start_camera(PlayCamera& camera, const Stage& stage, Vec3 pos);
// behind a ball at `pos`, facing `yaw`, close, looking `above` it
void camera_behind(PlayCamera& camera, Vec3 pos, int yaw, float above = 0.5f);
// it stays level for the ball's first steps
void follow_ball(PlayCamera& camera, const Ball& ball, int level_steps, int most_pitch);
void watch_goal(PlayCamera& camera, const Ball& ball);
// the how-to's (camera flag 2): it doesn't turn to where the monkey heads
void follow_ball_straight(PlayCamera& camera, const Stage& stage, const Ball& ball);
// how far over the ball the camera looks: game 2's camera.c BALL_LOOKAT_HEIGHT
float how_to_look_above(const Stage& stage);
void watch_fall_out(PlayCamera& camera, const Ball& ball); // decomp: camera_func_4
// turns it to look that way
void face(PlayCamera& camera, Vec3 direction);

// monkey.cpp: how the monkey stands. It is in the world because the camera turns to where it faces
void step_monkey(const World& world, const Stage& stage, Ball& ball);
Angle find_heading(const Ball& ball);

// the first of a player's balls; nullptr if they have none
const Ball* find_ball(const World& world, int player);
// the ball a player's camera, tilt and retry go by: with multi ball the first still up, else the first through the
// goal, else the last to fall; with one ball, that one
const Ball* lead_ball(const World& world, int player);
void add_cue(World& world, CueKind kind, int player, int value, Vec3 pos);
