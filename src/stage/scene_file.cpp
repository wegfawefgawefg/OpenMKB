#include "stage/scene_file.hpp"

#include "disc/big_endian.hpp"
#include "math/trig.hpp"

#include <cfloat>
#include <cmath>

// how many values each key type has. decomp2: keyframeValueCounts
static constexpr std::uint8_t key_values[6] = {0, 1, 2, 3, 1, 1};

static bool read_name(std::span<const std::uint8_t> file, std::uint32_t at, std::string& out) {
    out.clear();
    for (; at < file.size() && file[at] != 0; ++at) {
        out.push_back(static_cast<char>(file[at]));
        if (out.size() > 64) {
            return false;
        }
    }
    return at < file.size();
}

// an object's channels, read in the file's order. decomp2: scn_joints_load_channels, scn_read_channel
static bool read_motion(std::span<const std::uint8_t> file, std::uint32_t at, SceneFile& out, SceneObject& object) {
    if (at + 0x1C > file.size()) {
        return false;
    }
    const int joint_count = be16(file, at + 4);
    std::uint32_t info = be32(file, at + 8);
    std::uint32_t counts = be32(file, at + 0xC);
    std::uint32_t times = be32(file, at + 0x10);
    std::uint32_t types = be32(file, at + 0x14);
    std::uint32_t values = be32(file, at + 0x18);
    if (joint_count > 16) {
        return false;
    }
    object.joints.assign(static_cast<std::size_t>(joint_count), {});
    for (int joint = 0; joint < joint_count; ++joint) {
        // 4 bytes each: the joint, a pad, its channels' bits
        if (info + 4 > file.size() || file[info] != joint) {
            continue;
        }
        const std::uint16_t flags = be16(file, info + 2);
        info += 4;
        for (int channel = 0; channel < 10; ++channel) {
            if (!(flags >> (9 - channel) & 1)) {
                continue;
            }
            if (counts + 2 > file.size()) {
                return false;
            }
            const std::uint16_t count = be16(file, counts);
            counts += 2;
            SceneChannel& read = object.joints[static_cast<std::size_t>(joint)][static_cast<std::size_t>(channel)];
            read.first = static_cast<std::uint32_t>(out.keys.size());
            read.count = count;
            for (int i = 0; i < count; ++i) {
                if (times + 2 > file.size() || types >= file.size()) {
                    return false;
                }
                SceneKey key{static_cast<float>(be16(file, times)), file[types], 0, 0, 0};
                const int n = key.type < 6 ? key_values[key.type] : 0;
                if (values + 4 * static_cast<std::uint32_t>(n) > file.size()) {
                    return false;
                }
                // decomp2: read_channel_keyframe_values
                if (n == 1) {
                    key.value = be_float(file, values);
                } else if (n == 2) {
                    key.in = key.out = be_float(file, values);
                    key.value = be_float(file, values + 4);
                } else if (n == 3) {
                    key.in = be_float(file, values);
                    key.out = be_float(file, values + 4);
                    key.value = be_float(file, values + 8);
                }
                out.keys.push_back(key);
                times += 2;
                types += 1;
                values += 4 * static_cast<std::uint32_t>(n);
            }
        }
    }
    return true;
}

// decomp2: load_scene_data, g_parse_scene_data
bool parse_scene_file(std::span<const std::uint8_t> file, SceneFile& out, std::string& error) {
    out = {};
    for (std::uint32_t at = 0; at + 0x14 <= file.size() && be32(file, at) != 0; at += 0x14) {
        SceneDef& scene = out.scenes.emplace_back();
        const std::uint32_t objects = be32(file, at);
        const int count = be16(file, at + 8);
        scene.length = be16(file, at + 0xA);
        scene.stage = static_cast<std::int32_t>(be32(file, at + 0xC));
        scene.ape_scene = static_cast<std::int32_t>(be32(file, at + 0x10));
        if (!read_name(file, be32(file, at + 4), scene.name) || objects + count * 0x10u > file.size() ||
            out.scenes.size() > 64) {
            error = "a scene past the file's end";
            return false;
        }
        for (int i = 0; i < count; ++i) {
            const std::uint32_t def = objects + static_cast<std::uint32_t>(i) * 0x10;
            SceneObject& object = scene.objects.emplace_back();
            const std::uint16_t kind = be16(file, def);
            object.kind = kind < static_cast<std::uint16_t>(SceneObjectKind::count) ? static_cast<SceneObjectKind>(kind)
                                                                                    : SceneObjectKind::count;
            object.param = be16(file, def + 0xC);
            object.link = be16(file, def + 0xE);
            if (!read_name(file, be32(file, def + 8), object.name) || !read_motion(file, be32(file, def + 4), out, object)) {
                error = "an object past the file's end";
                return false;
            }
        }
    }
    return true;
}

// decomp2: interpolate_channel_keyframes, u_crazy_interpolation_stuff, interpolate_linear
static float sample(const SceneFile& file, const SceneChannel& channel, float t, float none) {
    if (channel.count == 0) {
        return none;
    }
    const SceneKey* keys = file.keys.data() + channel.first;
    int next = 0;
    while (next < channel.count && !(std::fabs(keys[next].frame - t) < FLT_EPSILON) && keys[next].frame <= t) {
        ++next;
    }
    if (next == channel.count) {
        return keys[channel.count - 1].value;
    }
    if (next == 0 || std::fabs(keys[next].frame - t) < FLT_EPSILON) {
        return keys[next].value;
    }
    const SceneKey& a = keys[next - 1];
    const SceneKey& b = keys[next];
    if (a.type == 5) {
        return a.value;
    }
    if (a.type == 4) {
        return a.value + (b.value - a.value) * (t - a.frame) / (b.frame - a.frame);
    }
    // Hermite, the slopes a frame at 30 a second
    float dt = b.frame - a.frame;
    const float u = (t - a.frame) / dt;
    const float u2 = u * u;
    const float f5 = u * u2 - u2;
    dt *= static_cast<float>(1.0 / 30.0);
    return a.value + (f5 + f5 - u2) * (a.value - b.value) + dt * (f5 * (a.out + b.in) - a.out * (u2 - u));
}

SceneJointPose pose_scene_joint(const SceneFile& file, const SceneObject& object, int joint, float frame) {
    SceneJointPose pose;
    pose.turn = identity();
    if (joint < 0 || joint >= static_cast<int>(object.joints.size())) {
        return pose;
    }
    const auto& channels = object.joints[static_cast<std::size_t>(joint)];
    pose.on = sample(file, channels[0], frame, 1);
    pose.pos = {sample(file, channels[1], frame, 0), sample(file, channels[2], frame, 0),
                sample(file, channels[3], frame, 0)};
    pose.rot = {sample(file, channels[4], frame, 0), sample(file, channels[5], frame, 0),
                sample(file, channels[6], frame, 0)};
    pose.size = {sample(file, channels[7], frame, 1), sample(file, channels[8], frame, 1),
                 sample(file, channels[9], frame, 1)};
    // decomp2: u_interp_rot_motion: z, then y, then x, the radians to the original's angles
    constexpr float to_angle_units = 10430.378f;
    if (channels[6].count) {
        rotate_z(pose.turn, static_cast<int>(to_angle_units * pose.rot.z));
    }
    if (channels[5].count) {
        rotate_y(pose.turn, static_cast<int>(to_angle_units * pose.rot.y));
    }
    if (channels[4].count) {
        rotate_x(pose.turn, static_cast<int>(to_angle_units * pose.rot.x));
    }
    return pose;
}

bool scene_object_on(const SceneFile& file, const SceneObject& object, int frame) {
    if (object.joints.empty()) {
        return true;
    }
    return std::fabs(sample(file, object.joints[0][0], static_cast<float>(frame), 1) - 1.0f) < FLT_EPSILON;
}
