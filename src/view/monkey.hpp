#pragma once
// The monkeys inside the balls: what each is doing and how it stands. They only look: the world
// knows nothing of them.
#include "formats/motion.hpp"

// what a monkey goes by: its ball this step
struct MonkeyBall {
    Vec3 pos;
    Vec3 vel;                   // a step
    Mtx turn;                   // the ball's own, position left out
    Quat facing = {0, 0, 0, 1}; // how the monkey stands; it looks along its own -x
    float radius = 0.5f;
    bool floor = true;     // there is stage somewhere below
    int edge = -1;         // which of monkey_edge_points has nothing below it: 0-3, else -1
    bool hit_hard = false; // this step
    bool goal = false;
    bool rising = false; // carried off after a goal
    bool time_over = false;
    bool bonus_stage = false;
    int dance = 0; // which goal dance: 0-5, best with the most time left
    int sulk = 2;  // which time over: 2 or 3
    bool posed = false; // in this motion, whatever else it would do
    MotionGroup pose_group = MotionGroup::act;
    int pose_index = 0;
};

struct MotionPlayer {
    int motion = 1;
    int frame = 1;
    float fraction = 0;
    float rate = 1; // frames a step
};

struct HandPlayer {
    int motion = 0; // 0: at rest
    float frame = 1;
    bool runs = false; // by itself, else `closed` sets the frame
    float closed = 0;  // how far through, percent
    float closing = 0; // a step
    int closing_steps = 0;
};

// a face or an ear
struct FacePart {
    int kind = -1;
    float value = 0;
    float last = 0; // the step before's, to blend from
    int target = 0;
    float step = 0;
    int frames_left = 0;
    int key = 0; // the next FaceKey; 0 for none
};

struct MonkeyView {
    bool used = false;
    int edge = -1; // the last step's MonkeyBall::edge, for game 2's apes to teeter by
    Monkey monkey = Monkey::aiai;
    Quat facing = {0, 0, 0, 1}; // the world's, and the spin
    Quat last_facing = {0, 0, 0, 1};
    Mtx ball_turn;    // the step before's
    float rolled = 0; // how far it rolled the step before

    // what it is doing
    MotionGroup group = MotionGroup::act;
    int index = 12;
    MotionGroup next_group = MotionGroup::act;
    int next_index = 12;
    bool change_waits = false; // for the motion to end
    int steps_till_change = 0; // none may start before
    int loops = 0;             // times it has gone round
    bool stop_at_end = false;
    bool stopped = false;
    int dance = 0;         // the goal dance
    bool leaping = false;  // after it
    Angle spin = 0;        // and then spinning
    bool starting = false; // the drop into a stage
    int idle_steps = 0;

    // how it stands
    MotionPlayer now;
    MotionPlayer before; // runs on while `now` blends in
    bool before_runs = false;
    PoseParts frozen; // or stands still
    float blend = 0;
    float blend_frames = 0; // 0: no blend going on
    std::array<Mtx, body_bones> bones, last_bones;

    // the head: the way it looks, from the chest, and what at
    Vec3 head = {1, 0, 0};
    bool head_at_rest = false;
    bool has_look_point = false;
    Vec3 look_point = {0, 0, 0};
    float look_worth = 0;

    FacePart parts[5]; // the face, the hands (unused), the ears
    int blink = -1;    // steps into one
    int hair = 0;
    HandPlayer hands[2]; // left, right
    int hand_cue = -1;
};

// in a ball that is about to drop in
void start_monkey(const MotionSet& set, MonkeyView& view, Monkey monkey, const MonkeyBall& ball);
// once a world step
void step_monkey_view(const MotionSet& set, MonkeyView& view, const MonkeyBall& ball);
// the head toward view.look_point, or back to rest when it doesn't look; `ball_pos` where it is
void turn_monkey_head(MonkeyView& view, Vec3 ball_pos, bool looks);

// points round the monkey that it teeters at when there's no stage under one, or a long way down
void monkey_edge_points(const MonkeyView& view, const Vec3& ball_pos, Vec3 out[4]);
// something worth looking at: the goal, a banana, another ball. The best one offered before a step
// gets looked at in it
void offer_look_point(MonkeyView& view, const MonkeyBall& ball, const Vec3& point, float worth);

// decomp: new_ape_stat_motion. Goes into a motion, if it isn't in it already (monkey_motion.cpp)
void change_motion(const MotionSet& set, MonkeyView& view, MotionGroup group, int index);
// moves the motion on a step and poses the bones
void step_motion(const MotionSet& set, MonkeyView& view);
const MotionChoice& current_choice(const MotionSet& set, const MonkeyView& view);
