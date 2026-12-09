// Posing: a motion's curves at one moment, to the skeleton's bones.
#include "formats/motion.hpp"
#include "math/trig.hpp"

#include <algorithm>
#include <cmath>

// what a bone does with its curves
enum class Joint : std::uint8_t {
    root,  // is at its point, turned
    turn,  // is turned
    aim,   // is turned, then points at what the next bone reaches for
    reach, // the same, then bends so that the bone two after it gets there: the shoulders, the hips
    bend,  // the second half of a reach: the elbows, the knees
};

struct JointRule {
    Joint joint;
    int parent;
    bool turns; // has curves for its turn
    bool knee;  // bends backward
};

// decomp: lbl_80114E64, and the children in motskl.bin
static constexpr JointRule body_rules[body_bones] = {
    {Joint::root, -1, true, false},  {Joint::aim, 0, true, false},    // root, chest
    {Joint::turn, 1, false, false},                                   // neck
    {Joint::aim, 2, true, false},    {Joint::turn, 3, false, false},  // head
    {Joint::turn, 3, false, false},                                   //
    {Joint::turn, 2, true, false},   {Joint::reach, 6, true, false},  // left arm
    {Joint::bend, 7, false, false},  {Joint::turn, 8, false, false},  //
    {Joint::turn, 9, true, false},                                    //
    {Joint::turn, 2, true, false},   {Joint::reach, 11, true, false}, // right arm
    {Joint::bend, 12, false, false}, {Joint::turn, 13, false, false}, //
    {Joint::turn, 14, true, false},                                   //
    {Joint::turn, 0, true, false},   {Joint::turn, 16, false, false}, // pelvis
    {Joint::reach, 17, true, false}, {Joint::bend, 18, false, true},  // left leg
    {Joint::turn, 19, false, false}, {Joint::turn, 20, true, false},  //
    {Joint::turn, 21, true, false},                                   //
    {Joint::reach, 17, true, false}, {Joint::bend, 23, false, true},  // right leg
    {Joint::turn, 24, false, false}, {Joint::turn, 25, true, false},  //
    {Joint::turn, 26, true, false},
};
static constexpr int pelvis = 16;

// the bones that end up in the picture; a blend leaves the rest alone
static constexpr bool blended[body_bones] = {
    true,  true, false, true,  false, true, true,  true, true, false, true, true,  true, true,
    false, true, true,  false, true,  true, false, true, true, true,  true, false, true, true};

// decomp: interpolate_channel_keyframes
static float channel_value(const MotionSet& set, const MotionChannel& channel, float frame) {
    if (channel.key_count == 0) {
        return 0;
    }
    const MotionKey* first = &set.keys[channel.first_key];
    const MotionKey* end = first + channel.key_count;
    const MotionKey* after = std::upper_bound(
        first, end, frame, [](float at, const MotionKey& key) { return at < key.frame; });
    if (after == first) {
        return first->value;
    }
    if (after == end) {
        return end[-1].value;
    }
    const MotionKey& a = after[-1];
    const MotionKey& b = *after;
    const float part = (frame - a.frame) / (b.frame - a.frame);
    const float seconds = (b.frame - a.frame) / 30;
    const float squared = part * part;
    const float cubed_less = part * squared - squared;
    return a.value + (2 * cubed_less - squared) * (a.value - b.value) +
           seconds * (cubed_less * (a.slope_out + b.slope_in) - a.slope_out * (squared - part));
}

static void turn_about_z(Mtx& m, float sine, float cosine) {
    for (auto& row : m.m) {
        const float x = row[0];
        const float y = row[1];
        row[0] = x * cosine + y * sine;
        row[1] = y * cosine - x * sine;
    }
}

// turns the x axis to point along v
// decomp: calc_some_rotation_mtx_from_vec
static void aim_x_along(Mtx& m, const Vec3& v) {
    const float flat = std::sqrt(v.x * v.x + v.y * v.y);
    const float size = length(v);
    if (flat <= 0) {
        return;
    }
    turn_about_z(m, v.y / flat, v.x / flat);
    // the same about y
    const float y_sine = -v.z / size;
    const float y_cosine = flat / size;
    for (auto& row : m.m) {
        const float x = row[0];
        const float z = row[2];
        row[0] = x * y_cosine - z * y_sine;
        row[2] = x * y_sine + z * y_cosine;
    }
}

// the cosine of the corner between sides a and b of a triangle
// decomp: law_of_cosines_sin_cos
static float corner_cosine(float a, float b, float opposite) {
    return std::clamp((a * a + b * b - opposite * opposite) / (2 * a * b), -1.0f, 1.0f);
}

static float sine_of(float cosine) {
    return std::sqrt(1 - cosine * cosine);
}

// decomp: u_interp_rot_motion
static void turn_bone(const MotionSet& set, const std::array<MotionChannel, 6>& channels,
                      float frame, float mirror, Mtx& m) {
    if (channels[5].key_count != 0) {
        rotate_z(m, to_angle(radians_to_angle * channel_value(set, channels[5], frame)));
    }
    if (channels[4].key_count != 0) {
        rotate_y(m, to_angle(radians_to_angle * mirror * channel_value(set, channels[4], frame)));
    }
    if (channels[3].key_count != 0) {
        rotate_x(m, to_angle(radians_to_angle * mirror * channel_value(set, channels[3], frame)));
    }
}

// where a bone reaches for, in the monkey's space. Motions are a quarter turn from models
// decomp: u_interp_pos_motion, u_update_skel_anim
static Vec3 reach_point(const MotionSet& set, const Motion& motion, int bone, float frame) {
    const auto& channels = motion.channels[bone];
    const Vec3 point = {channel_value(set, channels[0], frame),
                        channel_value(set, channels[1], frame),
                        channel_value(set, channels[2], frame)};
    return {point.z, point.y, -point.x};
}

// decomp: u_joint_tree_calc_some_matrix, u_joint_tree_calc_some_other_matrix
void pose_body(const MotionSet& set, Monkey monkey, int motion_number, float frame,
               std::array<Mtx, body_bones>& bones) {
    const Motion& motion = set.motions[motion_number];
    const Skeleton& skeleton = set.skeletons[static_cast<int>(monkey)];
    float bend_cosine = 0; // of the reach being done

    for (int i = 0; i < body_bones; ++i) {
        const JointRule& rule = body_rules[i];
        Mtx& bone = bones[i];
        bone = rule.parent >= 0 ? bones[rule.parent] : identity();

        // put it on its parent and turn it
        if (rule.joint == Joint::root) {
            bone = translation(reach_point(set, motion, i, frame));
            rotate_y(bone, 0x4000);
        }
        translate(bone, skeleton.body[i]);
        if (rule.turns) {
            turn_bone(set, motion.channels[i], frame, 1, bone);
        }
        if (i == pelvis) {
            bone = multiply(bone, skeleton.pelvis_turn);
        }

        switch (rule.joint) {
        case Joint::root:
        case Joint::turn:
            break;
        case Joint::aim:
            aim_x_along(bone, inverse_point(bone, reach_point(set, motion, i + 1, frame)));
            break;
        case Joint::reach: {
            const Vec3 target = inverse_point(bone, reach_point(set, motion, i + 2, frame));
            const float distance = length(target);
            const float upper = skeleton.body[i + 1].x;
            const float lower = skeleton.body[i + 2].x;
            const float cosine = corner_cosine(upper, distance, lower);
            const float sine = body_rules[i + 1].knee ? sine_of(cosine) : -sine_of(cosine);
            bend_cosine = corner_cosine(upper, lower, distance);
            aim_x_along(bone, target);
            turn_about_z(bone, sine, cosine);
            break;
        }
        case Joint::bend:
            turn_about_z(bone, rule.knee ? -sine_of(bend_cosine) : sine_of(bend_cosine),
                         -bend_cosine);
            break;
        }
    }
}

// decomp: joint_anim_apply, u_create_joints_from_hardcoded_arrays
void pose_hand(const MotionSet& set, Monkey monkey, bool right, int motion_number, float frame,
               std::array<Mtx, hand_bones>& bones) {
    static constexpr int parents[hand_bones] = {-1, 0, 1,  2,  0, 4,  5,  0, 7,
                                                8,  0, 10, 11, 0, 13, 14, 15};
    static constexpr int thumb = 13;
    const Motion& motion = set.motions[motion_number];
    const Skeleton& skeleton = set.skeletons[static_cast<int>(monkey)];
    // the hand motions are the right hand's
    const float mirror = right ? 1.0f : -1.0f;

    bones[0] = identity();
    for (int i = 1; i < hand_bones; ++i) {
        Mtx& bone = bones[i];
        bone = bones[parents[i]];
        translate(bone, skeleton.hands[right ? 1 : 0][i]);
        if (i == thumb) {
            rotate_z(bone, to_angle(radians_to_angle * 0.868703f));
            rotate_y(bone, to_angle(radians_to_angle * mirror * 0.259482f));
            rotate_x(bone, to_angle(radians_to_angle * mirror * -0.555503f));
        } else {
            turn_bone(set, motion.channels[i], frame, mirror, bone);
        }
    }
}

// the nearest bone above that is blended; the root's is none
static int blended_parent(int bone) {
    int parent = body_rules[bone].parent;
    while (parent > 0 && !blended[parent]) {
        parent = body_rules[parent].parent;
    }
    return parent;
}

static Vec3 place_of(const Mtx& m) {
    return {m.m[0][3], m.m[1][3], m.m[2][3]};
}

// decomp: mathutil_quat_slerp
Quat slerp(const Quat& from, const Quat& to, float part) {
    float cosine = from.x * to.x + from.y * to.y + from.z * to.z + from.w * to.w;
    const float sign = cosine < 0 ? -1.0f : 1.0f;
    cosine *= sign;
    float from_part = 1 - part;
    float to_part = part;
    if (cosine < 0.999999f) {
        const float angle = std::acos(cosine);
        from_part = std::sin((1 - part) * angle) / std::sin(angle);
        to_part = std::sin(part * angle) / std::sin(angle);
    }
    to_part *= sign;
    return {from_part * from.x + to_part * to.x, from_part * from.y + to_part * to.y,
            from_part * from.z + to_part * to.z, from_part * from.w + to_part * to.w};
}

// decomp: u_iter_joints_80089BD4
void pose_to_parts(const std::array<Mtx, body_bones>& bones, PoseParts& out) {
    for (int i = 0; i < body_bones; ++i) {
        if (!blended[i]) {
            continue;
        }
        const int parent = blended_parent(i);
        out.turns[i] = to_quat(bones[i]);
        out.places[i] =
            parent >= 0 ? inverse_point(bones[parent], place_of(bones[i])) : place_of(bones[i]);
    }
}

// decomp: u_iter_joints_8008A124, u_iter_joints_8008A3A4
void blend_pose(const PoseParts& from, float part, std::array<Mtx, body_bones>& bones) {
    for (int i = 0; i < body_bones; ++i) {
        if (!blended[i]) {
            continue;
        }
        Quat turn = slerp(from.turns[i], to_quat(bones[i]), part);
        normalize(turn);
        Vec3 place;
        const int parent = blended_parent(i);
        if (parent >= 0) {
            place = transform_point(bones[parent], from.places[i]);
        } else {
            const Vec3 to = place_of(bones[i]);
            const Vec3& start = from.places[i];
            place = start + (to - start) * part;
        }
        bones[i] = to_mtx(turn);
        bones[i].m[0][3] = place.x;
        bones[i].m[1][3] = place.y;
        bones[i].m[2][3] = place.z;
    }
}
