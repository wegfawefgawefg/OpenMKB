// Monkey Soccer's replay, recorded by the view. decomp2: mini_futsal.c futsal_record, futsal_find_goal,
// futsal_replay_init, futsal_replay_main, futsal_show_replay
#include "view/soccer_replay.hpp"

#include "math/trig.hpp"
#include "world/world.hpp"

#include <algorithm>
#include <cmath>

static int wrapped(int frame) {
    return (frame % soccer_replay_frames + soccer_replay_frames) % soccer_replay_frames;
}

// the shortest way round from one turn to another
static Quat slerp(Quat from, const Quat& to, float part) {
    float cosine = from.x * to.x + from.y * to.y + from.z * to.z + from.w * to.w;
    if (cosine < 0) {
        from = {-from.x, -from.y, -from.z, -from.w};
        cosine = -cosine;
    }
    float a = 1 - part, b = part;
    if (cosine < 0.9999f) {
        const float angle = std::acos(cosine);
        const float sine_of = std::sin(angle);
        a = std::sin((1 - part) * angle) / sine_of;
        b = std::sin(part * angle) / sine_of;
    }
    Quat out = {from.x * a + to.x * b, from.y * a + to.y * b, from.z * a + to.z * b, from.w * a + to.w * b};
    const float size = std::sqrt(out.x * out.x + out.y * out.y + out.z * out.z + out.w * out.w);
    if (size > 0) {
        out = {out.x / size, out.y / size, out.z / size, out.w / size};
    }
    return out;
}

static SoccerManPose man_pose(const SoccerMan& man) {
    SoccerManPose pose;
    pose.pos = man.pos;
    pose.vel = man.vel;
    pose.ball_rot = man.ball_rot;
    pose.face = man.face;
    pose.mot_scene = man.mot_scene;
    pose.mot_state = man.mot_state;
    pose.mot_sub = man.mot_sub;
    pose.mirror = man.mirror;
    pose.tackle = man.tackle;
    pose.mot_frame = man.mot_frame;
    return pose;
}

// decomp2: futsal_record
static void record(SoccerReplay& replay, const World& world) {
    // a step seen again (a correction from the host) takes its own place back
    while (replay.recorded > 0 && replay.frames[replay.cur].tick >= world.tick) {
        replay.cur = wrapped(replay.cur - 1);
        --replay.recorded;
    }
    const Soccer& soccer = world.soccer;
    replay.cur = wrapped(replay.cur + 1);
    replay.recorded = std::min(replay.recorded + 1, soccer_replay_frames);
    SoccerFrame& frame = replay.frames[replay.cur];
    frame.tick = world.tick;
    frame.ball_pos = soccer_ball_pos(soccer);
    frame.ball_rot = soccer_ball_rot(soccer);
    frame.kicker = soccer.ball.kicker;
    frame.kick = soccer.kick.active;
    for (int i = 0; i < soccer_men; ++i) {
        frame.men[i] = man_pose(soccer.men[i]);
    }
}

static int team_of_man(int man) {
    return std::clamp(man, 0, soccer_men - 1) / soccer_side;
}

// back through the recording to the goal, and the last kicks before it. decomp2: futsal_find_goal
static void find_goal(SoccerReplay& replay, const World& world) {
    SoccerGoal& goal = replay.goal;
    goal.team = std::clamp<int>(world.soccer.state.goal_team, 0, 1);
    const float side = world.soccer.state.side[goal.team];
    int frame = replay.end;
    const SoccerFrame* rec = &replay.frames[frame];
    do {
        rec = &replay.frames[frame];
        if (-side * rec->ball_pos.x > 16.0f) {
            break;
        }
        frame = wrapped(frame - 1);
    } while (frame != replay.end);
    do {
        rec = &replay.frames[frame];
        if (-side * rec->ball_pos.x <= 16.0f) {
            break;
        }
        frame = wrapped(frame - 1);
    } while (frame != replay.end);
    int n = 0;
    goal.kicks[0] = {frame, rec->kicker, 4};
    n++;
    bool found = false;
    do {
        do {
            rec = &replay.frames[frame];
            if (rec->kick) {
                break;
            }
            frame = wrapped(frame - 1);
        } while (frame != replay.end);
        SoccerGoalKick& kick = goal.kicks[n];
        SoccerGoalKick& later = goal.kicks[n - 1];
        kick = {frame, rec->kicker, 0};
        if (!found && team_of_man(kick.man) == goal.team) {
            kick.flags |= 2;
            goal.scorer = kick.man;
            goal.scorer_kick = n;
            found = true;
        }
        if (n > 1 && kick.man != later.man) {
            if (team_of_man(kick.man) == team_of_man(later.man)) {
                kick.flags |= 1;
                later.flags |= 8;
            } else {
                later.flags |= 0x10;
            }
        }
        if (kick.man != later.man &&
            (n == 1 || (later.man != goal.kicks[n - 2].man &&
                        team_of_man(later.man) == team_of_man(goal.kicks[n - 2].man)))) {
            later.flags |= 0x20;
        }
        frame = wrapped(frame - 1);
        n++;
    } while (n < 8 && frame != replay.end);
    goal.count = n;
    if (!found) {
        goal.scorer = goal.kicks[0].man;
        goal.scorer_kick = 1;
    }
    goal.scorer = std::clamp(goal.scorer, 0, soccer_men - 1);
}

// decomp2: futsal_replay_init (the part that picks the frames)
static void begin_replay(SoccerReplay& replay, const World& world) {
    replay.end = replay.cur;
    find_goal(replay, world);
    replay.start = wrapped(replay.goal.kicks[replay.goal.scorer_kick].frame - 12);
    int frames = wrapped(replay.end - replay.start);
    if (frames > 60) {
        frames = 60;
        replay.start = wrapped(replay.end - frames);
    }
    if (frames > replay.recorded - 1) { // not that much was recorded
        replay.start = wrapped(replay.end - std::max(replay.recorded - 1, 0));
    }
    replay.shown_from = world.tick;
    replay.showing = true;
}

void step_soccer_replay(SoccerReplay& replay, const World& world) {
    if (world.screen != Screen::soccer) {
        replay.recorded = 0;
        replay.showing = false;
        return;
    }
    const SoccerStage stage = world.soccer.state.state;
    if (stage == SoccerStage::game) {
        record(replay, world);
    }
    if (stage != SoccerStage::replay) {
        replay.showing = false;
    } else if (!replay.showing) {
        begin_replay(replay, world);
    }
}

// recorded frames played since the start, and the most there are
static float replay_played(const SoccerReplay& replay, const World& world, float part) {
    const float played = (static_cast<float>(world.tick - replay.shown_from) + part) * soccer_replay_speed;
    const float most = static_cast<float>(wrapped(replay.end - replay.start));
    return std::clamp(played, 0.0f, most);
}

float soccer_replay_time(const SoccerReplay& replay, const World& world, float part) {
    const int frames = wrapped(replay.end - replay.start);
    if (!replay.showing || frames == 0) {
        return 1;
    }
    return std::min(replay_played(replay, world, part) / static_cast<float>(frames), 1.0f);
}

// between two recorded frames. decomp2: futsal_show_replay
static SoccerPoses replay_poses(const SoccerReplay& replay, const World& world, float part) {
    const float played = replay_played(replay, world, part);
    const int whole = static_cast<int>(played);
    const float frac = played - static_cast<float>(whole);
    const int cur = wrapped(replay.start + whole);
    const SoccerFrame& a = replay.frames[cur];
    const SoccerFrame& b = cur == replay.end ? a : replay.frames[wrapped(cur + 1)];
    const SoccerFrame& before = replay.frames[wrapped(cur - 1)];
    const float t = 1 - frac;
    SoccerPoses poses;
    poses.replay = true;
    poses.ball_pos = a.ball_pos * t + b.ball_pos * frac;
    poses.ball_rot = slerp(a.ball_rot, b.ball_rot, frac);
    for (int i = 0; i < soccer_men; ++i) {
        const SoccerManPose& from = a.men[i];
        const SoccerManPose& to = b.men[i];
        SoccerManPose& man = poses.men[i];
        man = from;
        man.pos = from.pos * t + to.pos * frac;
        man.ball_rot = slerp(from.ball_rot, to.ball_rot, frac);
        man.face.sin = from.face.sin * t + to.face.sin * frac;
        man.face.cos = from.face.cos * t + to.face.cos * frac;
        const float size = std::sqrt(man.face.sin * man.face.sin + man.face.cos * man.face.cos);
        if (size > 0) {
            man.face.sin /= size;
            man.face.cos /= size;
        }
        man.vel = from.pos - before.men[i].pos;
        if (from.mot_frame <= to.mot_frame && from.mot_sub == to.mot_sub && from.mot_state == to.mot_state &&
            from.mot_scene == to.mot_scene) {
            man.mot_frame = from.mot_frame * t + to.mot_frame * frac;
        }
    }
    return poses;
}

SoccerPoses soccer_poses(const SoccerReplay& replay, const World& last, const World& world, float part) {
    if (replay.showing && world.soccer.state.state == SoccerStage::replay) {
        return replay_poses(replay, world, part);
    }
    SoccerPoses poses;
    const Soccer& now = world.soccer;
    const Soccer& before = last.soccer;
    const Vec3 ball_before = soccer_ball_pos(before);
    poses.ball_pos = ball_before + (soccer_ball_pos(now) - ball_before) * part;
    poses.ball_rot = slerp(soccer_ball_rot(before), soccer_ball_rot(now), part);
    for (int i = 0; i < soccer_men; ++i) {
        SoccerManPose& man = poses.men[i];
        man = man_pose(now.men[i]);
        man.pos = before.men[i].pos + (now.men[i].pos - before.men[i].pos) * part;
        man.ball_rot = slerp(before.men[i].ball_rot, now.men[i].ball_rot, part);
    }
    return poses;
}
