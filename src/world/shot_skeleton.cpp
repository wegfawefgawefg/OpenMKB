// The bosses' skeleton player: the bones posed from a motion's key curves, the motion before blended away.
// Mirrors and two-bone reaches (the apes' ape_anim.c) aren't used by the bosses' files. decomp2: ape_anim.c
#include "world/shot_skeleton.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/shot_data.hpp"

static constexpr float degrees_to_angle = 182.04445f;
static constexpr float pi_f = 3.14159265f;

// the same on every machine
static double sine_of(double x) {
    while (x > 3.141592653589793) {
        x -= 6.283185307179586;
    }
    while (x < -3.141592653589793) {
        x += 6.283185307179586;
    }
    double term = x, sum = x;
    for (int n = 2; n < 24; n += 2) {
        term = -term * x * x / (n * (n + 1));
        sum += term;
    }
    return sum;
}

static float arc_sine_part(float x) { // |x| <= 0.5
    const float z = x * x;
    const float p =
        (((4.2163199048e-2f * z + 2.4181311049e-2f) * z + 4.5470025998e-2f) * z + 7.4953002686e-2f) * z +
        1.6666752422e-1f;
    return p * z * x + x;
}

static float arc_cosine(float x) {
    if (x >= 1) {
        return 0;
    }
    if (x <= -1) {
        return pi_f;
    }
    if (x > 0.5f) {
        return 2 * arc_sine_part(square_root((1 - x) * 0.5f));
    }
    if (x < -0.5f) {
        return pi_f - 2 * arc_sine_part(square_root((1 + x) * 0.5f));
    }
    return 1.5707964f - arc_sine_part(x);
}

Quat boss_quat_times(Quat a, Quat b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y + a.y * b.w + a.z * b.x - a.x * b.z,
            a.w * b.z + a.z * b.w + a.x * b.y - a.y * b.x, a.w * b.w - (a.x * b.x + a.y * b.y + a.z * b.z)};
}

Quat boss_quat_slerp(Quat a, Quat b, float t) {
    float cos_angle = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    if (cos_angle < 0) {
        cos_angle = -cos_angle;
        b = {-b.x, -b.y, -b.z, -b.w};
    }
    float from = 1 - t, to = t;
    if (1.0f - cos_angle > 0.000001f) {
        const float angle = arc_cosine(cos_angle);
        const auto s = static_cast<float>(sine_of(angle));
        from = static_cast<float>(sine_of((1.0f - t) * angle)) / s;
        to = static_cast<float>(sine_of(t * angle)) / s;
    }
    return {from * a.x + to * b.x, from * a.y + to * b.y, from * a.z + to * b.z, from * a.w + to * b.w};
}

Quat boss_quat_undo(Quat a, Quat b) {
    return boss_quat_times(a, {-b.x, -b.y, -b.z, b.w});
}

Quat boss_quat_roll(float r, Vec3 vel, Vec3 up) {
    Vec3 axis = cross(vel, up);
    normalize(axis);
    float speed = length(vel);
    if (speed > pi_f * r - tiny) {
        speed = pi_f * r - tiny;
    }
    const Angle angle = to_angle(static_cast<double>(0.159154936671f * speed / r * 65536.0f));
    return quat_from_axis(axis, static_cast<Angle>(-angle));
}

Angle boss_turn_y_of(const Mtx& m) {
    return arc_tangent(m.m[0][2], m.m[2][2]);
}

void turn_y_sc(Mtx& m, float s, float c) {
    const Mtx r = {{{c, 0, s, 0}, {0, 1, 0, 0}, {-s, 0, c, 0}}};
    m = multiply(m, r);
}

void turn_x_sc(Mtx& m, float s, float c) {
    const Mtx r = {{{1, 0, 0, 0}, {0, c, -s, 0}, {0, s, c, 0}}};
    m = multiply(m, r);
}

void turn_z_sc(Mtx& m, float s, float c) {
    const Mtx r = {{{c, -s, 0, 0}, {s, c, 0, 0}, {0, 0, 1, 0}}};
    m = multiply(m, r);
}

void play_boss_motion(BossMotion& motion, const ApeMotions& motions, std::string_view name, int blend) {
    const int index = ape_name_index(motions.names, name);
    if (index < 0 || index >= static_cast<int>(motions.motions.size())) {
        return;
    }
    motion.before = -1;
    motion.blend_time = motion.blend_length = 0;
    if (blend > 0 && motion.motion >= 0) {
        motion.before = motion.motion;
        motion.before_frame = motion.frame;
        motion.blend_length = static_cast<float>(blend);
    }
    motion.motion = static_cast<std::int16_t>(index);
    motion.frame = 1;
    motion.end = static_cast<float>(motions.motions[static_cast<std::size_t>(index)].frames);
    motion.loops = 0;
}

void advance_boss_motion(BossMotion& motion) {
    if (motion.before >= 0) {
        motion.blend_time += 1;
        if (motion.blend_time >= motion.blend_length) {
            motion.before = -1;
            motion.blend_time = motion.blend_length = 0;
        }
    }
    const float start = 1, loop = 1;
    const float speed = motion.speed;
    if ((motion.frame += speed) > motion.end) {
        motion.frame = motion.frame - ((motion.end + speed) - loop);
        motion.loops += 1;
    } else if (motion.frame < start) {
        motion.frame = motion.frame + ((motion.end - speed) - start);
        motion.loops += 1;
    }
}

bool boss_motion_ended(const BossMotion& motion) {
    return motion.end - motion.frame - motion.speed < tiny;
}

// a channel at a frame. decomp2: eval_keys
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
    const float span = static_cast<float>(key[1].frame - key[0].frame);
    const float t = (frame - key[0].frame) / span;
    switch (key[0].flags & 3) {
    case 1:
        return value + t * (next - value);
    case 0: {
        const float t2 = t * t;
        const float t3 = t2 * t;
        value = value * (1.0f + (2.0f * t3 - 3.0f * t2)) + next * (-2.0f * t3 + 3.0f * t2);
        value += 0.033333335f * span * (key[0].slope_out * (t + (t3 - 2.0f * t2)) + key[1].slope_in * (t3 - t2));
        return value;
    }
    default:
        return value;
    }
}

static bool channels(const ApeMotions& motions, const ApeMotion& motion, std::size_t bone, int channel, float frame,
                     Vec3& out) {
    if (bone >= motion.bones.size()) {
        return false;
    }
    float* values[3] = {&out.x, &out.y, &out.z};
    bool any = false;
    for (int i = 0; i < 3; ++i) {
        const ApeKeyRun run = motion.bones[bone][static_cast<std::size_t>(channel + i)];
        if (run.count != 0 && run.first + run.count <= motions.keys.size()) {
            *values[i] = channel_value(&motions.keys[run.first], run.count, frame);
            any = true;
        }
    }
    return any;
}

struct RawBone {
    Mtx mtx;
    Vec3 local; // on its parent
    Vec3 scale;
};

// each bone from its channels, on its parent's unblended matrix. decomp2: fn_1_10C598
static void pose_raw(const ShotSkeleton& skeleton, int index, float frame, std::vector<RawBone>& out) {
    const ApeMotions& motions = skeleton.motions;
    const ApeMotion& motion = motions.motions[static_cast<std::size_t>(index)];
    out.resize(skeleton.def.bones.size());
    for (std::size_t i = 0; i < skeleton.def.bones.size(); ++i) {
        const ApeBoneDef& def = skeleton.def.bones[i];
        Mtx m = def.parent >= 0 ? out[static_cast<std::size_t>(def.parent)].mtx : identity();
        const Vec3 parent_scale = def.parent >= 0 ? out[static_cast<std::size_t>(def.parent)].scale : Vec3{1, 1, 1};
        Vec3 pos = def.translation;
        channels(motions, motion, i, 6, frame, pos);
        out[i].local = pos;
        pos = transform_point(m, pos);
        m.m[0][3] = pos.x;
        m.m[1][3] = pos.y;
        m.m[2][3] = pos.z;
        m = multiply(m, def.rotation1);
        Vec3 turn = {0, 0, 0};
        if (channels(motions, motion, i, 3, frame, turn)) {
            rotate_z(m, static_cast<int>(degrees_to_angle * turn.z));
            rotate_y(m, static_cast<int>(degrees_to_angle * turn.y));
            rotate_x(m, static_cast<int>(degrees_to_angle * turn.x));
        } else {
            m = multiply(m, def.rotation2);
        }
        Vec3 size = {1, 1, 1};
        channels(motions, motion, i, 0, frame, size);
        out[i].scale = {size.x * parent_scale.x, size.y * parent_scale.y, size.z * parent_scale.z};
        out[i].mtx = m;
    }
}

// decomp2: fn_1_10BE3C, g_smth_with_quat_slerp: each bone on its parent, turned part of the way from the pose
// it blends away from
void pose_boss(const ShotSkeleton& skeleton, const BossMotion& motion, std::vector<Mtx>& bones) {
    bones.clear();
    const int count = static_cast<int>(skeleton.motions.motions.size());
    if (!skeleton.okay || motion.motion < 0 || motion.motion >= count) {
        return;
    }
    std::vector<RawBone> now, before;
    pose_raw(skeleton, motion.motion, motion.frame, now);
    const bool blending = motion.before >= 0 && motion.before < count && motion.blend_time < motion.blend_length;
    const float t = blending ? motion.blend_time / motion.blend_length : 1.0f;
    if (blending) {
        pose_raw(skeleton, motion.before, motion.before_frame, before);
    }
    bones.resize(now.size());
    for (std::size_t i = 0; i < now.size(); ++i) {
        const ApeBoneDef& def = skeleton.def.bones[i];
        Vec3 pos;
        if (def.parent < 0) {
            const Vec3 to = {now[i].mtx.m[0][3], now[i].mtx.m[1][3], now[i].mtx.m[2][3]};
            const Vec3 from = blending ? Vec3{before[i].mtx.m[0][3], before[i].mtx.m[1][3], before[i].mtx.m[2][3]} : to;
            pos = from + (to - from) * t;
        } else {
            const float distance = length(def.translation);
            pos = transform_point(bones[static_cast<std::size_t>(def.parent)],
                                  def.flags & 0x11 ? Vec3{distance, 0, 0} : now[i].local);
        }
        Mtx m = now[i].mtx;
        if (blending) {
            m = to_mtx(boss_quat_slerp(to_quat(before[i].mtx), to_quat(m), t));
        }
        m.m[0][3] = pos.x;
        m.m[1][3] = pos.y;
        m.m[2][3] = pos.z;
        scale(m, now[i].scale);
        bones[i] = m;
    }
}

Mtx boss_part_place(const Mtx& place, const std::vector<Mtx>& bones, const ShotSkelPart& part, float size,
                    bool place_first) {
    Mtx m = place;
    scale(m, {size, size, size});
    const Mtx& bone = part.bone < bones.size() ? bones[part.bone] : place;
    if (!place_first) {
        m = multiply(m, bone);
    }
    translate(m, part.pos);
    rotate_z(m, static_cast<int>(degrees_to_angle * part.rot.z));
    rotate_y(m, static_cast<int>(degrees_to_angle * part.rot.y));
    rotate_x(m, static_cast<int>(degrees_to_angle * part.rot.x));
    if (place_first) {
        m = multiply(m, bone);
    }
    return m;
}
