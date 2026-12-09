#include "view/monkey.hpp"

#include "math/trig.hpp"

#include <algorithm>
#include <cmath>

// a step's speed to the kilometers an hour the motions' limits are in
static constexpr float kmh = 216;
static constexpr float still = 0.06f / kmh;
static constexpr Vec3 forward = {-1, 0, 0}; // the monkey's own

// where the stage's starts are in MotionGroup::act
static constexpr int act_drop_in = 12;
static constexpr int act_bonus_done = 15;

// how far along the ball rolled: where the bit that touches the floor now was a step ago
// decomp: ball_post_update
static float ball_rolled(const Mtx& last, const Mtx& now, float radius) {
    Vec3 was = transform_vector(last, inverse_vector(now, {0, -radius, 0}));
    was.y += radius;
    return length(was);
}

// the goal dance, then the leap, then spinning
// decomp: choose_goal_ape_anim
static int goal_index(MonkeyView& view, const MonkeyBall& ball) {
    if (view.group != MotionGroup::goal) {
        view.dance = ball.dance;
    }
    const int dance = view.dance * 2;
    if (view.group != MotionGroup::goal) {
        return dance;
    }
    if (view.stopped) {
        view.stop_at_end = true;
        view.spin = static_cast<Angle>(view.spin + degrees(20));
        return dance + 1;
    }
    if (view.loops > 0 || view.leaping || ball.rising) {
        view.leaping = true;
        view.stop_at_end = true;
        return dance + 1;
    }
    return dance;
}

// the first choice of a group that goes as fast as this
static int choice_for_speed(const MotionSet& set, Monkey monkey, MotionGroup group, int first,
                            int count, float speed) {
    for (int i = 0; i < count - 1; ++i) {
        const MotionChoice& choice = motion_choice(set, monkey, group, first + i);
        if (choice.last || choice.speed_limit > speed) {
            return first + i;
        }
    }
    return first + count - 1;
}

// decomp: new_ape_stat_motion
static int idle_index(const MotionSet& set, const MonkeyView& view) {
    const int index = choice_for_speed(set, view.monkey, MotionGroup::idle, 0, 4,
                                       static_cast<float>(view.idle_steps) / 60);
    const MotionChoice& choice = motion_choice(set, view.monkey, MotionGroup::idle, index);
    if (!choice.last || view.now.motion == choice.motion) {
        return index;
    }
    // sits down first
    const MotionChoice& sitting = motion_choice(set, view.monkey, MotionGroup::idle, index + 1);
    const int sat = set.motions[view.now.motion].frames - choice.blend_frames;
    if (view.now.motion != sitting.motion || view.now.frame < sat) {
        return index + 1;
    }
    return index;
}

// decomp: u_choose_ape_anim
static void choose_motion(const MotionSet& set, MonkeyView& view, const MonkeyBall& ball,
                          bool falling, bool tumbling, bool idle, float walk_speed) {
    const float speed = length(ball.vel) * kmh;
    const int idle_steps = view.idle_steps;
    view.idle_steps = 0;

    if (ball.posed) {
        change_motion(set, view, ball.pose_group, ball.pose_index);
    } else if (falling) {
        change_motion(set, view, MotionGroup::fall, 0);
    } else if (ball.goal && ball.bonus_stage) {
        change_motion(set, view, MotionGroup::act, act_bonus_done);
    } else if (ball.goal) {
        change_motion(set, view, MotionGroup::goal, goal_index(view, ball));
    } else if (view.starting) {
        view.stop_at_end = true;
        view.starting = !view.stopped;
        change_motion(set, view, MotionGroup::act, act_drop_in);
    } else if (ball.time_over) {
        change_motion(set, view, MotionGroup::sad, ball.bonus_stage ? 0 : ball.sulk);
    } else if (tumbling) {
        int index = 2;
        while (index > 0 &&
               motion_choice(set, view.monkey, MotionGroup::tumble, index).speed_limit >= speed) {
            index -= 1;
        }
        change_motion(set, view, MotionGroup::tumble, index);
    } else if (ball.edge >= 0) {
        change_motion(set, view, MotionGroup::act,
                      choice_for_speed(set, view.monkey, MotionGroup::act, ball.edge * 3, 3,
                                       walk_speed * kmh));
    } else if (idle) {
        view.idle_steps = idle_steps;
        const int index = idle_index(set, view);
        view.idle_steps += 1;
        change_motion(set, view, MotionGroup::idle, index);
    } else {
        change_motion(
            set, view, MotionGroup::move,
            choice_for_speed(set, view.monkey, MotionGroup::move, 0, 13, walk_speed * kmh));
    }
}

static void turn_head(const MotionSet& set, MonkeyView& view, const Vec3& ball_pos) {
    turn_monkey_head(view, ball_pos, current_choice(set, view).looks && view.has_look_point);
}

// turns the head toward what is worth looking at
// decomp: ape_face_dir
void turn_monkey_head(MonkeyView& view, Vec3 ball_pos, bool looks) {
    if (!looks && view.head_at_rest) {
        return;
    }
    const Mtx facing = to_mtx(view.facing);
    Mtx chest = multiply(facing, view.bones[bone_chest]);
    rotate_z(chest, -0x4000);
    const Mtx head = multiply(facing, view.bones[bone_head]);

    Vec3 way = with_length(inverse_vector(chest, view.look_point - ball_pos), 1);
    if (looks) {
        view.head_at_rest = false;
    }
    if (!looks || way.x < -0.8f) {
        way = inverse_vector(chest, {head.m[0][0], head.m[1][0], head.m[2][0]});
    } else if (way.x < 0.09f) {
        way = view.head;
    }
    way.y = std::clamp(way.y, -0.3f, 0.4f);

    const float cosine = dot(with_length(way, 1), view.head);
    if (cosine > 0.996f || view.head_at_rest) {
        view.head = way;
        view.head_at_rest = !looks;
    } else {
        const float sine = std::sqrt(std::max(0.0f, 1 - cosine * cosine));
        const float turn = std::min((looks ? 5.0f : 8.0f) * (sine * 0.8f + 0.4f), 6.0f);
        // half of it, as the original's comes out
        const Quat step = quat_from_axis(cross(view.head, way), degrees(turn / 2));
        view.head = transform_vector(to_mtx(step), view.head);
    }
    normalize(view.head);

    const Vec3 wanted = inverse_vector(head, transform_vector(chest, view.head));
    view.bones[bone_head] =
        multiply(view.bones[bone_head], to_mtx(quat_between({1, 0, 0}, with_length(wanted, 1))));
}

void start_monkey(const MotionSet& set, MonkeyView& view, Monkey monkey, const MonkeyBall& ball) {
    view = {};
    view.used = true;
    view.monkey = monkey;
    view.facing = view.last_facing = ball.facing;
    view.starting = true;
    view.ball_turn = ball.turn;

    // straight into the drop
    const MotionChoice& choice = current_choice(set, view);
    view.now.motion = choice.motion;
    view.now.rate = choice.rate;
    view.hand_cue = set.first_hand_cue[choice.motion];
    pose_body(set, monkey, choice.motion, 1, view.bones);
    view.last_bones = view.bones;
}

// decomp: u_ball_ape_thread
void step_monkey_view(const MotionSet& set, MonkeyView& view, const MonkeyBall& ball) {
    view.last_facing = view.facing;
    view.last_bones = view.bones;

    const float rolled = ball_rolled(view.ball_turn, ball.turn, ball.radius);
    const float rolled_before = view.rolled;
    view.ball_turn = ball.turn;
    view.rolled = rolled;
    const bool falling = !ball.floor && ball.vel.y < -35 / kmh;
    const bool idle = !falling && rolled < still;
    // hit, or stopped dead
    const bool tumbling =
        ball.hit_hard || (length(ball.vel) > 7 / kmh && rolled * 100 < rolled_before);
    const bool walking = ball.goal || (!falling && !idle);

    choose_motion(set, view, ball, falling, tumbling, idle, walking ? rolled * 1.5f : 0);
    Mtx facing = to_mtx(ball.facing);
    rotate_y(facing, view.spin);
    view.facing = to_quat(facing);
    step_motion(set, view);
    turn_head(set, view, ball.pos);
    view.look_worth = 0;
}

// decomp: check_ball_teeter
void monkey_edge_points(const MonkeyView& view, const Vec3& ball_pos, Vec3 out[4]) {
    static constexpr Vec3 points[4] = {
        {0.3f, 0, 0}, {-0.25f, 0, 0}, {0.1f, 0, -0.2f}, {0.1f, 0, 0.2f}};
    const Vec3 way = transform_vector(to_mtx(view.facing), forward);
    Mtx place = translation(ball_pos);
    rotate_y(place, arc_tangent(-way.z, way.x));
    for (int i = 0; i < 4; ++i) {
        out[i] = transform_point(place, points[i]);
    }
}

// decomp: set_ball_look_point
void offer_look_point(MonkeyView& view, const MonkeyBall& ball, const Vec3& point, float worth) {
    Vec3 way = point - ball.pos;
    const float away = normalize(way);
    if (away > tiny) {
        worth /= away;
    }
    Vec3 going = ball.vel;
    normalize(going);
    // more so the way it's going, and the way it faces
    worth *= (dot(going, way) + 0.5f) * 0.75f;
    worth *= dot(transform_vector(to_mtx(view.facing), forward), way) + 0.5f;
    if (worth > view.look_worth) {
        view.look_worth = worth;
        view.has_look_point = true;
        view.look_point = point;
    }
}
