#pragma once
// The whole game everyone in the party shares, menus included: what is on screen, the stage, the
// players and their balls. step_world is the only thing that changes it, from inputs alone, so
// every machine in a party has the same one (docs/architecture.md "The world").
//
// Plain bytes: no pointers, no containers that allocate, fixed-width types, and no padding the
// compiler puts in (-Wpadded below makes it an error; write the padding out). A snapshot is a copy,
// the desync check is a hash of the bytes, and someone joining midway is sent them as they are.
#include "math/vec.hpp"
#include "stage/stage.hpp"
#include "world/dogfight.hpp"
#include "world/fight.hpp"
#include "world/golf.hpp"
#include "world/bowling.hpp"
#include "world/billiards.hpp"
#include "world/commend.hpp"
#include "world/ending.hpp"
#include "world/staff_roll.hpp"
#include "world/staff_roll2.hpp"
#include "world/name_entry2.hpp"
#include "world/name_entry.hpp"
#include "world/boat.hpp"
#include "world/shot.hpp"
#include "world/baseball.hpp"
#include "world/tennis.hpp"
#include "world/inputs.hpp"
#include "world/invade.hpp"
#include "world/race.hpp"
#include "world/rush.hpp"
#include "world/soccer.hpp"
#include "world/target.hpp"

#include <array>
#include <cstdint>
#include <type_traits>

struct GameData;

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wpadded"
#endif

inline constexpr int max_switches = 64;
inline constexpr int max_balls = 96; // more than players: multi ball
inline constexpr int max_bananas = 256; // a stage's
inline constexpr int max_jamabars = 32;

// every ball's, for now
inline constexpr float ball_radius = 0.5f;
inline constexpr float ball_gravity = 0.009799992f; // a step, a step
inline constexpr float ball_bounce = 0.5f;

inline constexpr int fly_in_steps = 240;
inline constexpr int countdown_steps = 120; // after the fly-in
inline constexpr int drop_in_steps = 24;    // the last of the countdown; all there is after a retry
inline constexpr int clock_steps = 60 * 60;
inline constexpr int fall_steps = 30;  // a ball that fell out is watched this long
inline constexpr int rise_steps = 150; // a ball in a goal floats this long before it rises
inline constexpr int goal_score_steps = 150; // after a goal its score is counted
inline constexpr int stage_over_steps = 210; // the goal's dance is over: its replay (360, cut to 60 after the rise)
inline constexpr int replay_skip_steps = 31; // into the replay, A goes on
inline constexpr int fall_replay_steps = 270; // alone with the original fall-out: FALL OUT, then two replays
inline constexpr int fall_replay_skip_steps = 61;
inline constexpr int ball_lost_steps = 120;  // after falling out or running out of time
inline constexpr int fall_skip_steps = 45;   // A goes on
inline constexpr int perfect_steps = 180; // decomp: submode_game_bonus_clear_init (the rise at 150 leaves 30: no cut)
inline constexpr int one_up_score = 10000; // 100 bananas: as much again as they scored, there being no lives
inline constexpr int most_falls = 9999;
inline constexpr int rough_floor_falls = 10; // a floor through after this many: the sad monkey and the continue song

// what the party is looking at
enum class Screen : std::uint8_t { menu, stage, race, target, golf, bowling, fight, billiards, dogfight, soccer, boat,
                                   shot, baseball, tennis,
                                   cutscene }; // Story's scenes: each machine plays World::cutscene by itself

// stage-hash: off
// the menus the leader takes the party through (menu.cpp)
// Both games' menus are one: the first page, the courses of both and the party games of both are
// shared; what was picked from them has its own game's pages.
enum class MenuPage : std::uint8_t {
    first,
    main,        // every course of both games
    party_games, // every party game of both
    target,
    modes, // Original, Rush, Race
    golf,
    // game 2's
    story_stages,
    race, // Monkey Race's rules
    bowling,
    fight,
    billiards,
    dogfight,
    soccer,
    boat,
    shot,
    baseball,
    tennis,
    practice_floors, // Practice's floors of the course picked
    count
};
// what was taken flies to the middle flashing this long before the next page; into play, twice as
// long, B taking it back in the first half and the screen going black in the second.
// decomp2: g_sel_ngc_item_selected (unk8 60 or 120), g_called_when_fading_to_storymode
inline constexpr int menu_accept_steps = 60;
inline constexpr int menu_start_steps = 120, menu_start_fade_steps = 60;
// Story's board after A: thrown off for 60, then a fade to white for 30. decomp2: scen_sel.c case 6,
// dmd_scen_game_init
inline constexpr int story_fade_steps = 30;
inline constexpr int story_pick_steps = 60 + story_fade_steps;

// items of MenuPage::first: the two big ones, then the small ones, the things to play first
enum FirstItem { first_main, first_party_games, first_party, first_monkey, first_stages, first_invade, first_theatre,
                 first_music, first_settings, first_items };

// items of MenuPage::main: game 1's courses, then their Extras; game 2's Story and Challenge courses,
// then theirs. The originals only offered an Extra after its course was cleared; ours are all here
// from the start (nothing locked), each under its own course
enum MainItem {
    main_beginner,
    main_advanced,
    main_expert,
    main_master,
    main_beginner_extra,
    main_advanced_extra,
    main_expert_extra,
    main_story,
    main_beginner2,
    main_advanced2,
    main_expert2,
    main_master2,
    main_beginner2_extra,
    main_advanced2_extra,
    main_expert2_extra,
    main_master2_extra,
    main_items
};
inline constexpr int main_first2 = main_story; // the first of game 2's
// the grid's four rows: game 1's courses, their Extras, game 2's courses, theirs
inline constexpr int main_row_first[5] = {main_beginner, main_beginner_extra, main_story, main_beginner2_extra,
                                          main_items};
inline int main_row(int item) {
    return item < main_beginner_extra ? 0 : item < main_story ? 1 : item < main_beginner2_extra ? 2 : 3;
}
// its column in half pitches of game 2's five: game 1's sit between game 2's, an Extra under its course
inline int main_column(int item) {
    const int at = item - main_row_first[main_row(item)];
    switch (main_row(item)) {
    case 0:
    case 1: return 2 * at + 1;
    case 2: return 2 * at;
    default: return 2 * at + 2;
    }
}

// items of MenuPage::party_games: game 1's six, then game 2's twelve. A new one is an item here, in
// menu_ready and take_item (world/menu.cpp), and a name and picture in screens/menus_party.cpp
enum PartyGame {
    party_race,
    party_fight,
    party_target,
    party_billiards,
    party_bowling,
    party_golf,
    party_race2,
    party_fight2,
    party_target2,
    party_billiards2,
    party_bowling2,
    party_golf2,
    party_boat,
    party_shot,
    party_dogfight,
    party_soccer,
    party_baseball,
    party_tennis,
    party_games_count
};
inline constexpr int party_first2 = party_race2; // the first of game 2's

struct Menu {
    MenuPage page;
    std::uint8_t cursor;
    std::uint8_t held_steps;   // a direction has been held
    std::uint8_t accept_steps; // left of the flash, 0 for none
    std::uint16_t steps;       // since the page came up
    std::uint8_t back;         // it was come back to
    std::uint8_t held_way;     // which way is held: 0 none, 1 up, 2 down, 3 left, 4 right
};
// stage-hash: on

struct Random {
    std::uint32_t state;
};

enum class BallState : std::uint8_t {
    waiting, // above the start, not seen yet
    drop_in, // starts falling
    play,
    goal, // has gone through one: floats to a stop, then rises
};

struct Ball {
    Vec3 pos;
    Vec3 prev_pos;
    Vec3 vel;      // a step
    Mtx transform; // the ball's own space to the world's
    Mtx prev_transform;
    Quat spin;                 // how it turns each step, in its own space
    Quat monkey;               // how the monkey inside stands; it faces -x
    float hit_speed;           // into the hardest thing it hit this step: 0 or below
    std::int32_t steps;        // since it dropped in
    Angles rot;                // transform's: y, x, z
    Angle heading;             // where the monkey is going: turns the camera
    std::uint16_t state_steps; // since it went through a goal or fell out
    std::uint16_t goal;        // which, counted through the groups
    BallState state;
    GoalKind goal_kind;
    std::uint8_t used;
    std::uint8_t player; // who drives it
    std::uint8_t on_ground;
    std::uint8_t was_on_ground; // a step ago
    std::uint8_t fell_out;
    std::uint8_t rising; // up and away after a goal
};

// a camera that steers: a stick pushed up rolls the ball away from it
enum class CameraState : std::uint8_t { start, play, look, goal, fall_out }; // look: the player turns it

struct PlayCamera {
    Vec3 eye;
    Vec3 look_at;
    Vec3 eye_vel;
    Vec3 trail;  // behind the ball, level with look_at
    Angles rot;  // y, x, z
    Angle pitch; // of the trail
    Angle turn;  // rot.y's last change
    CameraState state;
    std::uint8_t pad;
};

enum class PlayerPhase : std::uint8_t {
    waiting,  // for the stage to start
    dropping, // the ball comes down
    go,       // the one step in which control begins
    play,
};

struct Player {
    std::uint8_t here; // in the party
    std::uint8_t monkey;
    std::uint8_t ball_colour;
    PlayerPhase phase;
    PadInput input;          // this step's
    PadInput last_input;     // the step before's, for what was just pressed
    Vec3 up;                 // game 2: which way is up, for this player's balls; the tilt is from it
    Angle tilt_x, tilt_z;    // of the world, for this player's balls
    std::uint8_t drop_steps; // left of dropping
    std::uint8_t glove;      // wants the boxing glove, when everyone picks their own
    FallOut fall_out;
    std::uint8_t watching;  // in the party with no ball and no turn (watch.cpp)
    std::uint8_t play_soon; // asked to play again: from the next stage, round or hole
    std::uint8_t record; // its lone result's place in its own machine's records: RecordAnswer
    std::uint16_t turn_idle; // steps they have done nothing while it's their turn (turn_clock.cpp)
    PlayCamera camera; // follows the first of their balls
};

// Player::record: nothing asked, asked, no place, or record_place + the place (0 first, 5 the best
// lap alone). decomp2: fn_1_11E1C0's answer
enum RecordAnswer : std::uint8_t { record_unasked, record_asked, record_none, record_place, record_most = record_place + 5 };

// in the party and not only watching: has a ball, a turn, a place on the boards
inline bool plays(const Player& player) {
    return player.here && !player.watching;
}

// where an anim group is now and was a step ago. The transforms move things from where the stage
// file has them
struct GroupPose {
    Vec3 pos;
    Vec3 prev_pos;
    Angles rot;
    Angles prev_rot;
    Mtx transform;
    Mtx prev_transform;
    // game 2's
    std::int32_t steps; // where its motion is
    float seesaw_angle;
    float seesaw_prev_angle;
    float seesaw_vel;
    GroupMode mode;
    std::uint8_t pad[3];
};

// game 2: up until a ball pushes it, down until its groups stop doing as it said
enum class SwitchPhase : std::uint8_t { start, up, pressed, down };

struct SwitchState {
    float down; // how far, 0 or below
    float speed;
    SwitchPhase phase;
    std::uint8_t pushed;
    std::uint8_t quiet_steps; // none clicks as the stage starts
    std::uint8_t pad;
};

// ready: the fly-in and the countdown, then one step of go, then play
enum class StagePhase : std::uint8_t { ready, go, play };

enum class Course : std::uint8_t {
    none, // the same stage again and again
    beginner,
    advanced,
    expert,
    beginner_extra,
    advanced_extra,
    expert_extra,
    master,
    // game 2's
    beginner2,
    advanced2,
    expert2,
    beginner2_extra,
    advanced2_extra,
    expert2_extra,
    master2,
    master2_extra,
    story,
};

// how far the party has got, kept in the leader's save: Practice offers no more (practice.cpp)
inline constexpr int reached_courses = 16; // by Course, game 1's and game 2's
inline constexpr int reached_places = reached_courses + 10; // then Story's ten worlds
struct Reached {
    std::array<std::uint8_t, reached_places> floors; // the highest floor started; Story's: stages
    std::uint8_t pad[2];
};

// how far along a course the party is
struct CourseRun {
    Course course;
    std::uint8_t floor;     // from 1
    std::uint8_t jump;      // how many floors on the goal goes; 0 until there's been one
    std::uint8_t tries;     // at this floor before this one
    std::uint8_t fell;      // alone, a fall or the clock ran out: no Extra after Beginner or Advanced
    std::uint8_t practice;  // 1: Practice, the floor over and over
    std::uint8_t pad[2];
};

struct PlayerScore {
    std::int32_t score;
    std::int32_t practice_best; // Practice: the best score since it began
    std::int32_t practice_gain; // and how much the last goal beat it by; 0 for not
    std::int32_t clear_score; // of the goal they went through: what its time and colour are worth
    std::int32_t floor_score; // then with its bonuses; 0 once it has been counted
    std::uint16_t bananas;
    std::uint8_t jump; // the goal's
    std::uint8_t half; // the time left was over half: the score doubles
    std::uint16_t falls;       // on the course
    std::uint16_t floor_falls; // on this floor
};

// what holds up the stage
enum class StageEnd : std::uint8_t {
    none,
    fall_out, // alone, it ends the try
    time_over,
    perfect, // all a bonus floor's bananas
    results, // of the whole course
    standings, // Rush and Race: who did what on the stage
    extra_intro, // game 1: before Extra (or Master), the ball held over the last floor (extra_intro.cpp)
    ending,      // game 1: after the course, on the ending stage (ending.cpp)
    name_entry,  // game 1: after the ending, on stage 199 (name_entry.cpp)
    staff_roll,  // game 1: between the ending and name entry, on stage 197 (staff_roll.cpp)
    staff_roll2, // game 2: after Story's scene 10 and a cleared Challenge, on stage 0xC5 (staff_roll2.cpp)
    name_entry2, // game 2: after Challenge's staff roll and Story's last scene, on stage 200 (name_entry2.cpp)
    goal_replay, // after the goal's dance: the view plays the run again (view/goal_replay.cpp)
};

// a bar that slides 2.5 back and forth. decomp: struct Stobj
struct Jamabar {
    float offset;
    float speed;
    float at; // where it was put this step: pushes since then move `offset`
    float prev_at;
};

// what happened in a step that can be seen or heard; src/view and src/audio play them
enum class CueKind : std::uint8_t {
    none,
    drop_in,
    go,
    goal, // value: the GoalKind
    goal_rise,
    fall_out,
    time_over,
    bump,        // two balls; value: how hard, 0 to 100
    menu_move,   // the cursor
    menu_accept, // value: the MenuPage it was on << 8 | the item
    menu_back,   // value: the MenuPage left
    menu_own,    // value: a FirstItem that opens on the leader's own screen
    switch_down, // value: the GroupMode
    wormhole,    // pos: where it came out
    target, // value: the TargetCue
    banana, // value: 1 for a bunch
    bumper, // value: which, counted through the groups
    extra_life,
    rush_record, // the best time on the stage; value: how many there have been
    rush_best,   // a player's own best, not the stage's
    rush_nudge,  // player asks the leader to go on; value: the nudge's number, for its words
    rush_over,   // everyone has made it, or the race is won
    sound, // value: the original's number, and its volume (race.hpp)
    golf,  // value: the GolfCue
    bowling, // value: the BowlingCue, and above it what it says
    fight, // value: the FightCue, and more above it
    invasion, // value: the InvasionCue; player: the invader
    billiards, // value: the BilliardsCue, and above it what it says
    kick, // player: who the leader removed; value: 1 to block their machine till the party ends
    dogfight, // value: the DogfightCue, and more above it
    soccer,   // value: the SoccerCue
    boat, // value: the BoatCue
    shot, // value: the ShotCue
    baseball, // value: the BaseballCue, and above it what it says
    tennis,   // value: the TennisCue, and above it what it says
    commend,  // value: game 2's sound (commend.hpp)
    name_push, // game 1's name entry: a letter button; value: which (name_entry.hpp)
};
inline constexpr CueKind last_cue_kind = CueKind::name_push; // the last above: world_is_sound refuses any after it
struct Cue {
    CueKind kind;
    std::uint8_t player;
    std::uint16_t value;
    Vec3 pos;
};

// stage-hash: off
// a CueKind::sound's value in the ending and game 2's staff roll: a row of the table (the originals'
// SoundReq), not an id (u_play_sound_0)
inline constexpr int cue_sound_row = 0x8000;
// Story's running tally as the party plays it, from a new story to its name entry. decomp2: the story
// file's score, bananas and play time (scen_mode.c g_get_storymode_playtime_frames)
struct StoryTally {
    std::array<std::int32_t, max_players> score;   // each player's, at the last stage cleared
    std::array<std::uint16_t, max_players> bananas; // the same
    std::array<std::uint16_t, max_players> falls;   // every fall in Story, on cleared stages or not
    std::uint32_t steps;                            // the time played: stages, the board and the scenes
};

// game 2's play points for this game, only shown: nothing is bought with them. decomp2: unlock.c
// UnlockInfo gamePoints, goalCount
struct PlayPoints {
    std::int32_t points;
    std::uint8_t goals; // goals in a row without a retry (the bonus)
    std::uint8_t pad[3];
};
// stage-hash: on

struct World {
    std::uint32_t tick;
    Random random;
    Screen screen;
    Game game;
    std::uint16_t stage; // the game's own stage number; set it and the next step starts that stage
    std::uint8_t leader;
    std::uint8_t cue_count;
    Game started_game;
    StagePhase phase;
    std::uint16_t started_stage; // the one being played, 0 for none yet
    std::uint16_t ready_steps;   // left of ready
    // stage-hash: off
    Menu menu;
    // stage-hash: on
    std::uint8_t bumping; // balls bump into each other: the leader's to say
    std::uint8_t turns;   // party games: one after the other, not all at once. The leader's to say
    std::uint8_t target_length; // Monkey Target's rounds: 0 to 2 for 5, 10, 15
    std::uint8_t story_world; // whose stages its menu shows
    std::uint8_t golf_course; // Monkey Golf's holes: 0 all, 1 the first nine, 2 the last
    std::uint8_t glove_toy;   // the boxing glove on the courses: a GloveToy (glove.hpp)
    FallOut party_fall_out;   // with others, everyone's in Original and Race: the leader's to say
    std::uint8_t golf_match; // Monkey Golf 2: match play with two players (the leader's)
    RaceRules race_rules;
    std::int32_t stage_time;     // in steps: where the groups' motion is
    std::int32_t clock;          // steps left
    StageEnd end;
    std::uint8_t story_watch; // 1: the scene playing was asked for on Story's board, which comes back after it
    std::uint16_t end_steps;  // since `end` changed
    std::uint16_t end_skip;   // end_steps when the leader's A cut this end short (the Extra intro, the results), 0 if not
    std::uint16_t replay_steps; // the goal replay's length, from the floor's first goal; 0 for none yet
    std::uint32_t starts;     // how many times a stage has been started
    std::uint16_t bananas_left; // on the stage
    std::uint8_t multi_balls;   // monkeys each player drives in Rush and Race, 1 for one: the leader's to say
    std::uint8_t chained;       // they are a train on links, not a triangle
    CourseRun run;
    std::array<std::uint16_t, 10> story_done; // for each of Story's worlds, a bit a stage
    std::array<std::uint8_t, 100> story_order; // each world's stages in the order beaten, ten a world
    Reached reached;
    std::array<PlayerScore, max_players> scores;
    // stage-hash: off
    StoryTally story_tally;
    PlayPoints play_points;
    // stage-hash: on
    std::array<std::uint32_t, max_bananas / 32> bananas_taken; // a bit each, through the groups
    std::array<Jamabar, max_jamabars> jamabars;                // through the groups
    std::array<GroupPose, max_groups> groups;
    std::array<SwitchState, max_switches> switches; // counted through the groups
    std::array<Player, max_players> players;
    std::array<Ball, max_balls> balls;
    std::array<Cue, 64> cues; // this step's
    Race race;
    Target target;
    Rush rush;
    Golf golf;
    // Golf's hole-in-one replay, its second pass: the cup's and behind the ball's quarters (the stage's
    // circle is the view's: it goes by the stage's models). decomp: cameraInfo[1], cameraInfo[3]
    std::array<PlayCamera, 2> golf_cameras;
    Bowling bowling;
    std::uint8_t bowling_challenge; // the menu's: the ten patterns, not ten frames
    std::uint8_t bowling_special;   // game 2's SPECIAL MODE: 0 off, else its level + 1 (the leader's)
    std::uint8_t bowling_rule;      // game 2's NORMAL MODE: 0 ten pins, 1 nine, 2 Strike (the leader's)
    std::uint8_t cutscene; // Screen::cutscene's: one of author.c's table, Story's or an ending (course2.hpp)
    FightRules fight_rules;
    Fight fight;
    // stage-hash: off
    BilliardsRules billiards_rules;
    Billiards billiards;
    // stage-hash: on
    std::uint8_t allow_invasions; // strangers may invade: the leader's to say
    std::uint8_t bot_invaders;    // how often the world sends its own: 0 to 3, Off to Often; the leader's to say
    std::uint8_t cutscenes_off; // the leader's Enhancements row "Cutscenes" Off: every scene and ending skipped
    // stage-hash: off
    std::uint8_t theatre;       // the theatre is watching game 1's: 0 no, 1 an ending, 2 the staff roll, 3 game 2's staff roll (theatre.cpp)
    // stage-hash: on
    Invasion invasion;
    std::array<Glove, max_players> gloves; // the courses' boxing gloves (glove.cpp)
    // stage-hash: off
    DogfightRules dogfight_rules;
    Dogfight dogfight;
    SoccerRules soccer_rules;
    Soccer soccer;
    BoatRules boat_rules;
    BoatRace boat;
    ShotRules shot_rules;
    MonkeyShot shot;
    BaseballRules baseball_rules;
    Baseball baseball;
    TennisRules tennis_rules;
    Tennis tennis;
    Commend commend; // game 2's prize-giving over a party game's end
    Ending ending;   // game 1's, after a course (StageEnd::ending)
    NameEntry names; // game 1's, after the ending (StageEnd::name_entry)
    StaffRoll roll;  // game 1's, between them (StageEnd::staff_roll)
    StaffRoll2 roll2; // game 2's (StageEnd::staff_roll2)
    NameEntry2 names2; // game 2's (StageEnd::name_entry2)
    PartyRanking1 ranking1; // game 1's party ranking (name_entry1_party.cpp)
    // stage-hash: on
};

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
static_assert(std::is_trivially_copyable_v<World>);

// all zero, then a first party of one
void init_world(World& world, std::uint32_t seed);
void step_world(World& world, const Inputs& inputs, GameData& data);
// the stages the next steps may ask for (the floors a goal leads to, the track or ring a rules page
// has picked), read on their own threads now so no step waits for a disc (step.cpp)
void read_stages_ahead(GameData& data, const World& world);
std::uint64_t hash_world(const World& world);
// nothing in a world that came from another machine points outside its arrays (party.cpp)
bool world_is_sound(const World& world);
