// Game 2's skeleton player. decomp2: ape_anim.c
#include "formats/ape2_skeleton.hpp"

#include "formats/motion.hpp"
#include "math/trig.hpp"

// the files' turns are in degrees
static constexpr float degrees_to_angle = 182.04445f;
static constexpr int prev_channels = ape_channels;

static Vec3 place_of(const Mtx& m) {
    return {m.m[0][3], m.m[1][3], m.m[2][3]};
}

static void set_place(Mtx& m, Vec3 v) {
    m.m[0][3] = v.x;
    m.m[1][3] = v.y;
    m.m[2][3] = v.z;
}

static void rotate_zyx(Mtx& m, Vec3 turn) {
    rotate_z(m, static_cast<int>(degrees_to_angle * turn.z));
    rotate_y(m, static_cast<int>(degrees_to_angle * turn.y));
    rotate_x(m, static_cast<int>(degrees_to_angle * turn.x));
}

static Vec3 column(const Mtx& m, int c) {
    return {m.m[0][c], m.m[1][c], m.m[2][c]};
}

static void set_axes(Mtx& m, Vec3 x, Vec3 y, Vec3 z) {
    const Vec3 axes[3] = {x, y, z};
    for (int c = 0; c < 3; ++c) {
        m.m[0][c] = axes[c].x;
        m.m[1][c] = axes[c].y;
        m.m[2][c] = axes[c].z;
    }
}

// decomp2: init_component_state
void start_skeleton(ApeSkeleton& skeleton, const ApeSkeletonDef& def) {
    skeleton = {};
    for (const ApeBoneDef& in : def.bones) {
        ApeBone bone;
        bone.parent = in.parent;
        bone.flags = in.flags;
        bone.rotation1 = in.rotation1;
        bone.rotation2 = in.rotation2;
        bone.translation = in.translation;
        bone.distance = length(in.translation);
        bone.mtx = identity();
        skeleton.bones.push_back(bone);
    }
}

// decomp2: g_init_skeleton_animation
void start_motion(ApeSkeleton& skeleton, const ApeMotions& motions, const ApeTrack* range, int index) {
    if (index < 0 || index >= static_cast<int>(motions.motions.size())) {
        index = 0;
    }
    if (motions.motions.empty()) {
        return;
    }
    const ApeMotion& motion = motions.motions[index];
    skeleton.blend_time = 0;
    skeleton.blend_length = 0;
    skeleton.flags &= 0xA;
    skeleton.blend_pos = {0, 0, 0};
    ApeTrack& now = skeleton.now;
    if (range != nullptr) {
        now.end = now.end >= range->end ? range->end : static_cast<std::uint16_t>(motion.frames);
        now.start = range->start;
        now.loop = range->loop;
    } else {
        now.end = static_cast<std::uint16_t>(motion.frames);
        now.start = 1;
        now.loop = 1;
    }
    now.loops = 0;
    now.flags = 0;
    now.frames = static_cast<float>(motion.frames);
    now.frame = now.start;
    for (std::size_t i = 0; i < skeleton.bones.size(); ++i) {
        ApeBone& bone = skeleton.bones[i];
        for (int c = 0; c < ape_channels; ++c) {
            bone.keys[c] = i < motion.bones.size() ? motion.bones[i][c] : ApeKeyRun{};
        }
    }
}

// decomp2: g_unk_ape_anim1
void change_motion(ApeSkeleton& skeleton, const ApeMotions& motions, const ApeTrack& range,
                   int motion, int blend, int flags) {
    if (blend == 0) {
        start_motion(skeleton, motions, &range, motion);
        return;
    }
    const float start = skeleton.now.start;
    const float old_length = static_cast<float>(skeleton.now.end) - start;
    const float through = (skeleton.now.frame - start) / old_length;
    const std::uint16_t before_loops = skeleton.before.loops;
    skeleton.before = skeleton.now;
    skeleton.before.loops = before_loops;
    for (ApeBone& bone : skeleton.bones) {
        if (flags & 2) {
            for (int c = 0; c < ape_channels; ++c) {
                bone.keys[prev_channels + c] = bone.keys[c];
            }
        } else {
            bone.blend = to_quat(bone.mtx);
        }
    }
    start_motion(skeleton, motions, &range, motion);
    const float new_length = static_cast<float>(skeleton.now.end - skeleton.now.start);
    if (flags & 2) {
        skeleton.flags |= 1;
        skeleton.before.step *= old_length / new_length;
    }
    if (flags & 1) {
        skeleton.now.frame = skeleton.now.start + new_length * through;
    }
    skeleton.blend_length = static_cast<float>(blend);
    skeleton.blend_pos = place_of(skeleton.bones[0].mtx);
}

// a channel at a frame. decomp2: eval_keys (ape_anim.c)
static float channel_value(const ApeKey* key, int n, float frame) {
    if (frame < key[0].frame) {
        return key[0].value;
    }
    if (frame >= key[n - 1].frame) {
        return key[n - 1].value;
    }
    int k = 0;
    while (frame >= key[k + 1].frame) {
        ++k;
    }
    key += k;
    float value = key[0].value;
    const float next = key[1].value;
    const float length = static_cast<float>(key[1].frame - key[0].frame);
    const float t = (frame - key[0].frame) / length;
    switch (key[0].flags & 3) {
    case 1:
        return value + t * (next - value);
    case 0: {
        const float t2 = t * t;
        const float t3 = t2 * t;
        value = value * (1.0f + (2.0f * t3 - 3.0f * t2)) + next * (-2.0f * t3 + 3.0f * t2);
        value += 0.033333335f * length * (key[0].slope_out * (t + (t3 - 2.0f * t2)) + key[1].slope_in * (t3 - t2));
        return value;
    }
    default:
        return value;
    }
}

// three channels into out's x y z; those without keys are left. decomp2: fn_1_10D0E0
static bool channels_value(const ApeMotions& motions, const ApeBone& bone, int channel, float frame, Vec3& out) {
    float* values[3] = {&out.x, &out.y, &out.z};
    bool any = false;
    for (int i = 0; i < 3; ++i) {
        const ApeKeyRun run = bone.keys[channel + i];
        if (run.count != 0 && run.first + run.count <= motions.keys.size()) {
            *values[i] = channel_value(&motions.keys[run.first], run.count, frame);
            any = true;
        }
    }
    return any;
}

// two-bone chain: the bones above an end bone turn so that it reaches where its keys put it.
// decomp2: fn_1_10D7F8
static void reach(ApeSkeleton& skeleton, int index) {
    std::vector<ApeBone>& bones = skeleton.bones;
    ApeBone& bone = bones[index];
    ApeBone* chain[3];
    int n = 0;
    int p = bone.parent;
    while (p >= 0 && !(bones[p].flags & 2) && n < 2) {
        chain[n++] = &bones[p];
        p = bones[p].parent;
    }
    if (p < 0) {
        return;
    }
    ApeBone& top = bones[p];
    if (n == 0 || (n == 1 && chain[0]->distance > tiny)) {
        chain[n++] = &top;
    }
    Mtx m = top.mtx;
    Vec3 dir = place_of(bone.mtx) - place_of(m);
    float len = length(dir);
    normalize(dir);
    Vec3 up = column(m, 2);
    Vec3 side = cross(up, dir);
    normalize(side);
    up = cross(dir, side);
    set_axes(m, dir, side, up);
    if (n > 1) {
        const float a = chain[0]->distance;
        const float b = bone.distance;
        const float aa = a * a;
        len = (aa - b * b + len * len) / (2.0f * len);
        float h;
        if (a > len) {
            h = square_root(aa - len * len);
        } else {
            h = 0;
            len = a;
        }
        if (!(chain[0]->flags & 8)) {
            h = -h;
        }
        Vec3 v = transform_vector(m, {len, h, 0});
        const Vec3 elbow = place_of(chain[1]->mtx) + v;
        normalize(v);
        Vec3 up2 = column(m, 2);
        Vec3 side2 = cross(up2, v);
        normalize(side2);
        up2 = cross(v, side2);
        set_axes(m, v, side2, up2);
        chain[1]->mtx = m;
        v = place_of(bone.mtx) - elbow;
        normalize(v);
        Vec3 up3 = column(m, 2);
        Vec3 side3 = cross(up3, v);
        normalize(side3);
        up3 = cross(v, side3);
        set_axes(m, v, side3, up3);
        set_place(m, elbow);
        chain[0]->mtx = m;
    } else {
        chain[0]->mtx = m;
    }
    translate(m, {bone.distance, 0, 0});
    if (bone.flags & 4) {
        set_axes(m, {1, 0, 0}, {0, 1, 0}, {0, 0, 1});
    }
    bone.mtx = m;
}

// one bone from its channels at the frame; `before` the motion blended away from. decomp2: fn_1_10C598
static void pose_bone(ApeSkeleton& skeleton, const ApeMotions& motions, int index, bool before) {
    ApeBone& bone = skeleton.bones[index];
    const int channel = before ? prev_channels : 0;
    const float frame = before ? skeleton.before.frame : skeleton.now.frame;
    Mtx m = identity();
    Vec3 parent_scale = {1, 1, 1};
    if (bone.parent >= 0) {
        m = skeleton.bones[bone.parent].mtx;
        parent_scale = skeleton.bones[bone.parent].scale;
    }
    const bool mirrored = (skeleton.flags & 2) && index < static_cast<int>(skeleton.mirror.size());
    const ApeMirror mirror = mirrored ? skeleton.mirror[index] : ApeMirror{};
    const ApeBone* keys = &bone;
    if (mirrored && !(mirror.flags & 0x40) && mirror.bone < skeleton.bones.size()) {
        keys = &skeleton.bones[mirror.bone];
    }
    Vec3 pos;
    if (bone.flags & 1) {
        pos = transform_point(m, bone.translation);
        channels_value(motions, *keys, channel + 6, frame, pos);
    } else {
        pos = bone.translation;
        channels_value(motions, *keys, channel + 6, frame, pos);
    }
    if (mirrored) {
        if (mirror.flags & 1) {
            pos.x = -pos.x;
        }
        if (mirror.flags & 2) {
            pos.y = -pos.y;
        }
        if (mirror.flags & 4) {
            pos.z = -pos.z;
        }
    }
    if (!(bone.flags & 1)) {
        pos = transform_point(m, pos);
    }
    set_place(m, pos);
    bone.local = pos;
    m = multiply(m, bone.rotation1);
    if (mirrored) {
        rotate_zyx(m, {mirror.turn[0] * 45.0f, mirror.turn[1] * 45.0f, mirror.turn[2] * 45.0f});
    }
    Vec3 turn = {0, 0, 0};
    if (channels_value(motions, *keys, channel + 3, frame, turn)) {
        if (mirrored) {
            if (mirror.flags & 8) {
                turn.x = -turn.x;
            }
            if (mirror.flags & 0x10) {
                turn.y = -turn.y;
            }
            if (mirror.flags & 0x20) {
                turn.z = -turn.z;
            }
        }
        rotate_zyx(m, turn);
    } else {
        m = multiply(m, bone.rotation2);
    }
    bone.scale = {1, 1, 1};
    channels_value(motions, *keys, channel, frame, bone.scale);
    bone.scale = {bone.scale.x * parent_scale.x, bone.scale.y * parent_scale.y, bone.scale.z * parent_scale.z};
    bone.mtx = m;
    if (bone.flags & 1) {
        reach(skeleton, index);
        return;
    }
    if (bone.parent >= 0) {
        bone.local = inverse_point(skeleton.bones[bone.parent].mtx, bone.local);
    }
}

// one bone between two frames of its motion, `t` of the way. The left hand's mirror only turns x
// and y the other way. decomp2: fn_1_10CB70
static void pose_bone_between(ApeSkeleton& skeleton, const ApeMotions& motions, int index, float from,
                              float to, float t) {
    ApeBone& bone = skeleton.bones[index];
    Mtx m = identity();
    Vec3 parent_scale = {1, 1, 1};
    if (bone.parent >= 0 && !(bone.flags & 4)) {
        m = skeleton.bones[bone.parent].mtx;
        parent_scale = skeleton.bones[bone.parent].scale;
    }
    const auto mix = [t](Vec3 a, Vec3 b) { return a + (b - a) * t; };
    Vec3 pos = bone.flags & 1 ? transform_point(m, bone.translation) : bone.translation;
    Vec3 a = pos;
    channels_value(motions, bone, 6, from, a);
    channels_value(motions, bone, 6, to, pos);
    pos = mix(a, pos);
    if (!(bone.flags & 1)) {
        pos = transform_point(m, pos);
    }
    set_place(m, pos);
    bone.local = pos;
    m = multiply(m, bone.rotation1);
    Vec3 turn = {0, 0, 0};
    if (channels_value(motions, bone, 3, to, turn)) {
        Vec3 start = turn;
        channels_value(motions, bone, 3, from, start);
        turn = mix(start, turn);
        if (skeleton.flags & 2) {
            turn.x = -turn.x;
            turn.y = -turn.y;
        }
        rotate_zyx(m, turn);
    } else {
        m = multiply(m, bone.rotation2);
    }
    Vec3 size = {1, 1, 1};
    bone.scale = {1, 1, 1};
    channels_value(motions, bone, 0, from, size);
    channels_value(motions, bone, 0, to, bone.scale);
    bone.scale = mix(size, bone.scale);
    bone.scale = {bone.scale.x * parent_scale.x, bone.scale.y * parent_scale.y, bone.scale.z * parent_scale.z};
    bone.mtx = m;
    if (bone.flags & 1) {
        reach(skeleton, index);
        return;
    }
    if (bone.parent >= 0) {
        bone.local = inverse_point(skeleton.bones[bone.parent].mtx, bone.local);
    }
}

// the last pass: each bone on its parent, turned part of the way from where the blend started.
// decomp2: g_smth_with_quat_slerp
static void finish_pose(ApeSkeleton& skeleton) {
    float t;
    if (skeleton.blend_time < skeleton.blend_length) {
        t = skeleton.blend_time / skeleton.blend_length;
        skeleton.blend_time += 1.0f;
    } else {
        t = 1;
        skeleton.blend_time = 0;
        skeleton.blend_length = 0;
        skeleton.flags &= ~1;
    }
    for (std::size_t i = 0; i < skeleton.bones.size(); ++i) {
        ApeBone& bone = skeleton.bones[i];
        Vec3 pos;
        if (i == 0) {
            pos = skeleton.blend_pos + (skeleton.pos - skeleton.blend_pos) * t;
        } else {
            const Mtx m = bone.parent >= 0 ? skeleton.bones[bone.parent].mtx : identity();
            pos = bone.flags & 0x11 ? Vec3{bone.distance, 0, 0} : bone.local;
            pos = transform_point(m, pos);
        }
        Mtx m = bone.mtx;
        if (t < 1) {
            m = to_mtx(slerp(bone.blend, to_quat(m), t));
        }
        set_place(m, pos);
        scale(m, bone.scale);
        bone.mtx = m;
    }
}

// decomp2: g_unk_ape_anim2
static void advance_track(ApeTrack& track, float speed) {
    if (track.flags & 2) {
        return;
    }
    speed *= track.step;
    const float start = track.start;
    const float end = track.end;
    if ((track.frame += speed) > end) {
        if (track.flags & 1) {
            track.frame = end;
            track.flags |= 2;
            return;
        }
        const float loop = track.loop;
        track.start = track.loop;
        track.frame = track.frame - ((end + speed) - loop);
        ++track.loops;
        return;
    }
    if (track.frame < start) {
        if (track.flags & 1) {
            track.frame = start;
            track.flags |= 2;
            return;
        }
        track.frame = track.frame + ((end - speed) - start);
        track.start = track.loop;
        ++track.loops;
    }
}

// decomp2: fn_1_10BF98
void advance_skeleton(ApeSkeleton& skeleton) {
    advance_track(skeleton.now, skeleton.speed);
    if (skeleton.flags & 1) {
        advance_track(skeleton.before, skeleton.speed);
    }
}

// decomp2: fn_1_10BE3C
void pose_skeleton(ApeSkeleton& skeleton, const ApeMotions& motions) {
    const int count = static_cast<int>(skeleton.bones.size());
    if (skeleton.flags & 1) {
        for (int i = 0; i < count; ++i) {
            pose_bone(skeleton, motions, i, true);
        }
        for (ApeBone& bone : skeleton.bones) {
            bone.blend = to_quat(bone.mtx);
        }
    }
    for (int i = 0; i < count; ++i) {
        pose_bone(skeleton, motions, i, false);
    }
    if (count > 0) {
        skeleton.pos = place_of(skeleton.bones[0].mtx);
    }
    finish_pose(skeleton);
    if (!(skeleton.flags & 0x10)) {
        advance_skeleton(skeleton);
    }
    if (skeleton.now.flags & 2) {
        skeleton.flags |= 4;
    } else {
        skeleton.flags &= ~4;
    }
}

// decomp2: fn_1_10BFE8
void pose_skeleton_between(ApeSkeleton& skeleton, const ApeMotions& motions, float from, float to, float t) {
    for (int i = 0; i < static_cast<int>(skeleton.bones.size()); ++i) {
        pose_bone_between(skeleton, motions, i, from, to, t);
    }
    if (!skeleton.bones.empty()) {
        skeleton.pos = place_of(skeleton.bones[0].mtx);
    }
    finish_pose(skeleton);
}
