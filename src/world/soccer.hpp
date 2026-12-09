#pragma once
// Monkey Soccer (game 2): five a side on one pitch, two halves. The people split into the two
// teams (up to four a side), each runs his own man, and the computer runs everyone else.
// decomp2: mini_futsal.c, its structs in futsal.h, given words for names. Pointers are indices,
// the players' 241-frame paths are only their first place (`spot`), and the replay, the cloths and
// the skid marks are not here.
#include "math/vec.hpp"
#include "world/inputs.hpp"

#include <array>
#include <cstdint>

struct GameData;
struct Stage;
struct World;

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wpadded"
#endif

inline constexpr int soccer_men = 10; // man n is on team n / 5; n % 5 == 4 the keeper
inline constexpr int soccer_side = 5;
inline constexpr int soccer_keeper = 4;
inline constexpr int soccer_ball_path = 600;   // frames of the ball's planned path
inline constexpr int soccer_stage = 101;       // decomp2: futsal_init's load_stage(101)
inline constexpr int soccer_people_a_side = 4; // the keeper is always the computer's

// the leader's settings. decomp2: futsalSettings (sel.c's soccerSettings)
struct SoccerRules {
    std::uint8_t time;      // the match's minutes: 0..4 for 2, 3, 5, 10, 20 ([3]); a half is half
    std::uint8_t teams;     // 0: by player number in turn; 1: everyone against the computer
    std::uint8_t penalties; // after a draw, else more halves to a golden goal ([4])
    std::uint8_t level;     // the computer's, 0..5 ([5])
    std::array<std::uint8_t, 2> chara; // each team's monkeys: AiAi, MeeMee, Baby, GonGon ([1], [2])
    std::uint8_t mode;      // a SoccerMode ([0])
    std::uint8_t pad0;
};
// decomp2: futsalState.mode's values
enum class SoccerMode : std::uint8_t { exhibition, tournament, penalties };
inline constexpr int soccer_modes = 3;
inline constexpr int soccer_levels = 6;
inline constexpr int soccer_times = 5;

// decomp2: futsalState.state, the game's own names in its order
enum class SoccerStage : std::uint8_t {
    versusdisp,
    kickoff,
    game,
    replay,
    perform,
    restart,
    halftime,
    pk_coin,
    pk_restart,
    pk,
    gameover,
    ver_restart,
    commend,
    balltest,
    debugreplay,
    none = 0xFF, // before the first: the original's -1
};
inline constexpr int soccer_stages = 15;

// decomp2: futsalState.field, what is being played
enum class SoccerField : std::uint8_t { dribble, loose, pass, passget, shoot, halftime, pk };
inline constexpr int soccer_fields = 7;

// decomp2: FutsalPlayer.role, what a man is doing
enum class SoccerRole : std::uint8_t {
    dribble,
    pass,
    shoot,
    passget,
    base,
    path,
    defense,
    tackle,
    cover,
    keeper,
    pk_keep,
    pk_kick,
};
inline constexpr int soccer_roles = 12;

// decomp2: FutsalPlayer.move, how he moves
enum class SoccerMove : std::uint8_t { stop, dirchg, tostop, spd, acc };
inline constexpr int soccer_moves = 5;

// a direction on the pitch. decomp2: FutsalDir
struct SoccerDir {
    float sin, cos;
};

// the match: score, clock, teams. decomp2: FutsalMatch
struct SoccerMatch {
    std::int32_t half;       // 0, 1
    std::int32_t frame;      // since the start
    std::int32_t time;       // frames left of the half
    std::int32_t time_limit; // frames of a half
    std::array<std::uint32_t, 2> score;
    std::array<std::int8_t, 2> com;       // 1: nobody plays on the team
    std::array<std::int8_t, 2> tactics;   // 0 defense, 1 normal, 2 offense
    std::array<std::int8_t, 2> chara;     // the team's character
    std::array<std::int8_t, 2> formation; // comes with the character
    std::int8_t first_kickoff;            // the team that kicked off the first half
    std::int8_t kickoff;                  // the team that kicks off next
    std::int8_t replay;
    std::int8_t replay_freeze;
    std::int8_t radar;
    std::int8_t hud;
    std::int8_t pk_board;
    std::int8_t pose; // how a goal is celebrated, 0..4
    SoccerDir star_dir;
    Vec3 star_pos;
};

// what is going on now. decomp2: FutsalState
struct SoccerState {
    std::int8_t mode;  // 1: the computer's tournament
    std::int8_t round; // of it
    SoccerStage state;
    SoccerStage next_state;
    std::int32_t timer; // frames in this state
    std::int8_t goal_timer;  // frames since a goal, 0: none
    std::int8_t scorer;      // who kicked it in
    std::int8_t goal_team;   // who scored, -1 nobody
    SoccerField field;
    std::int8_t ball_player; // who has the ball or goes for it
    std::int8_t chaser;      // the other team's man for it
    std::array<std::int8_t, 2> cursor; // the man each team's first person (or the computer's pad) runs
    std::int8_t attack;  // the team with the ball
    std::int8_t dribble; // somebody is dribbling
    std::int8_t passer;  // who passed last (decomp: unk12)
    std::int8_t receiver;
    std::int8_t turned;  // the dribbler turned with the ball (decomp: unk14)
    std::uint8_t skip;   // teams that want to go on, bits
    std::int8_t think_time;
    std::int8_t think_left;
    std::int8_t penalties; // after a draw
    std::uint8_t pad0;
    std::int16_t pass_frames; // of the pass under way (decomp: unk1A)
    Vec3 pass_to;             // where it goes (decomp: unk1C)
    Vec3 turn_stick;          // the stick when the dribbler turned (decomp: unk28)
    std::array<float, 2> side;  // -1 or 1: the half each team defends
    std::array<float, 2> front; // x of each team's man furthest back
    std::array<std::uint8_t, 2> spots; // each team's formation now: a SoccerSpots value
    std::uint8_t pad1[2];
    float speed; // 1 normal
    std::array<std::int32_t, 2> kick_frame; // match.frame of each team's last kick in play
    std::array<std::int8_t, 2> kick_man;    // and its kicker
    std::int8_t star;          // whose goal is celebrated (decomp: futsalReplay.goal.scorer)
    std::int8_t replay_angle;  // the replay's view, 0..12 (decomp: futsalCamera.angle)
    std::int8_t perform_angle; // the celebration's: 0, 1, 4, 5, 8, 9 or 12
    std::uint8_t pad2;
    std::int16_t replay_steps; // the replay lasts: 4 steps a recorded frame
};

// one monkey on the pitch. decomp2: FutsalPlayer
struct SoccerMan {
    std::int8_t active;
    std::int8_t index; // in Soccer::men
    std::int8_t team;
    SoccerRole role;
    std::int8_t tackle; // frames left of a tackle
    SoccerMove move;
    std::int8_t action; // -1 or 0: running; 1..7 pick the motion
    std::int8_t action_sub;
    std::uint8_t action_frame; // motion frame * 4, 0xFF let it run
    std::int8_t mirror;        // the motion mirrored
    std::int8_t dribble;       // runs with the ball
    std::int8_t person;        // the party player running him, -1 the computer
    std::int8_t mot_scene;     // the motion the play asked for, as the ape shows it
    std::int8_t mot_state;
    std::int8_t mot_sub;
    std::uint8_t mot_frame;    // * 4
    std::uint8_t mot_frames;   // the motion's length, at most 63; 0 it never ends
    std::uint8_t pad0[3];
    std::int16_t mark;        // the skid mark he mends, -1 none
    std::int16_t kick_time;    // frames to the kick (decomp: unkBA8)
    Vec3 pos;
    Vec3 vel;
    Vec3 dest;      // where he goes
    Vec3 meet;      // where he can meet the ball
    Vec3 intercept; // where he can reach the ball
    Vec3 spot;      // his place at a restart (decomp: path[0])
    SoccerDir dir;  // towards the ball
    std::int16_t ball_time; // frames he needs to reach the ball
    std::int16_t meet_time; // frames to `meet`
    std::int32_t steer_time;
    float speed;
    Vec3 ball_vel; // his velocity towards `intercept`
    Vec3 meet_vel; // and towards `meet`
    Quat ball_rot; // the ball he stands in
    Quat ball_spin;
    SoccerDir face; // where he faces
};

// the ball: a kick works out its whole path. decomp2: FutsalBall
struct SoccerBall {
    std::int16_t cur; // frame of the path it is at
    std::int16_t prev;
    std::int16_t top;  // frame it starts to fall
    std::int8_t step;  // frames it moves a frame
    std::int8_t kicker;
    std::int8_t kick_kind; // the SoccerKick kind of the last kick (decomp: unk8)
    std::int8_t goal;   // the path goes through a goal
    std::int16_t goal_frame; // last frame in front of it
    std::array<Vec3, soccer_ball_path> pos;
    std::array<Quat, soccer_ball_path> rot;
    std::array<float, soccer_ball_path> squash; // y scale
};

// the coin before the penalties. decomp2: FutsalCoin
struct SoccerCoin {
    std::int8_t state; // 0 not there, 1 in the air, 2 lies
    std::uint8_t pad0;
    std::int16_t time;
    Vec3 pos;
    Vec3 vel;
    std::int16_t rot;
    std::int16_t spin;
};

// set plays and penalties. decomp2: FutsalPlay
struct SoccerPlay {
    float side;
    float speed;
    float power;
    std::uint8_t pad0;
    std::int8_t team;
    std::int8_t phase;
    std::uint8_t pad1;
    std::uint16_t kicked;
    std::int16_t count;
    std::uint32_t kick;
    std::array<std::uint32_t, 2> score;
    std::array<std::uint8_t, 2> in;
    std::array<std::uint8_t, 2> taken;
    std::uint8_t cpu_run;
    std::uint8_t cpu_aim; // 0 left, 1 middle, 2 right
    std::uint8_t pad2[2];
    float board_x;
    float board_y;
    float board_scale;
    SoccerCoin coin;
    SoccerDir coin_dir;
};

// the kick asked for this frame. decomp2: FutsalKick
struct SoccerKick {
    std::int8_t active;
    std::uint8_t kind; // the smaller goes first
    std::int8_t player;
    std::int8_t target;
    Vec3 from;
    Vec3 to; // a place, or the velocity
    float height;
    std::int32_t frames;
    float gravity;
};

// a pad on the pitch, a person's or the computer's. decomp2: FutsalPad
struct SoccerPad {
    std::int8_t neutral;
    std::uint8_t pad0[3];
    Vec3 stick; // unit, on the pitch
    Vec3 dir;   // turned along a wall
    float tilt; // 0..1
    std::uint16_t held;    // GameCube button bits (soccer_pad_a ...)
    std::uint16_t pressed;
    std::int16_t timer_a;  // frames an A press still counts
    std::int16_t timer_b;
};

// a sound the ball makes later: its bounces are known at the kick. decomp2: FutsalDelayedSound
struct SoccerDelayedSound {
    std::uint8_t flags; // 1 free, 2 the ball's
    std::uint8_t pad0;
    std::int16_t time;
    std::int16_t sound;
    std::uint8_t pad1[2];
};

// the commentator, one line after the other. decomp2: FutsalSoundQueue
struct SoccerSoundQueue {
    std::int8_t head;
    std::int8_t tail;
    std::array<std::int16_t, 16> sound;
    std::uint8_t pad0[2];
    std::array<std::int32_t, 16> time;
};

// a moment that sounds. Cue::value: low 6 bits the SoccerCue, above it the original's sound id
enum class SoccerCue : std::uint8_t {
    pass,            // futsal_sound_pass
    flick,           // futsal_sound_flick
    shot,            // futsal_sound_shot
    touch,           // futsal_sound_touch
    bounce,          // futsal_sound_bounce (delayed)
    tackle,          // futsal_sound_tackle
    net,             // futsal_sound_net (delayed)
    whistle_end,     // futsal_sound_end
    end_jingle,      // futsal_sound_end's later one
    whistle_start,   // futsal_sound_start
    commentary,      // futsal_queue_sound, played from the queue
    goal,            // futsal_check_goal: a goal is in
    half_time,       // the half is over
    game_over,       // the match is over
    announce,        // futsal_versus_init's call: the match, the round, penalties
    menu_go,         // futsal_commend_main: A pressed to go on
};
inline constexpr int soccer_cues = 16;

struct Soccer {
    SoccerMatch match;
    SoccerState state;
    std::array<SoccerMan, soccer_men> men;
    SoccerBall ball;
    SoccerPlay play;
    SoccerKick kick;
    std::array<SoccerPad, 2> pads;                 // each team's: its first person's, or the computer's
    std::array<SoccerPad, max_players> person_pads; // each person's own
    std::array<std::int8_t, max_players> man_of;    // each person's man, -1 none
    std::array<std::uint8_t, max_players> team_of;
    std::array<SoccerDelayedSound, 8> delayed;
    SoccerSoundQueue queue;
    Vec3 cpu_stick; // where the computer pushes its stick (decomp: futsalCpuStick, one for both)
};

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

inline int soccer_cue_of(int value) {
    return value & 0x3F;
}
inline int soccer_cue_sound(int value) {
    return value >> 6;
}

// GameCube pad bits, as the original reads them
inline constexpr std::uint16_t soccer_pad_left = 0x0001, soccer_pad_right = 0x0002, soccer_pad_down = 0x0004,
                               soccer_pad_up = 0x0008, soccer_pad_z = 0x0010, soccer_pad_r = 0x0020,
                               soccer_pad_l = 0x0040, soccer_pad_a = 0x0100, soccer_pad_b = 0x0200,
                               soccer_pad_x = 0x0400, soccer_pad_y = 0x0800, soccer_pad_start = 0x1000;

// soccer.cpp
void start_soccer(World& world);
void step_soccer(World& world, GameData& data);
int soccer_half_seconds(const SoccerRules& rules);
int soccer_think_time(const SoccerRules& rules);
void soccer_charas(Soccer& soccer, const SoccerRules& rules);
bool soccer_is_sound(const World& world);
void add_soccer_cue(World& world, SoccerCue cue, int player, Vec3 pos, int sound = 0);
// for the view
Vec3 soccer_ball_pos(const Soccer& soccer);
Quat soccer_ball_rot(const Soccer& soccer);
float soccer_ball_squash(const Soccer& soccer);
