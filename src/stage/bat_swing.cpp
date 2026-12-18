#include "stage/bat_swing.hpp"

#include "formats/ape2_skeleton.hpp"
#include "math/mtx.hpp"
#include "stage/ballpark_stage.hpp"
#include "stage/game_data.hpp"

#include <cstdio>
#include <cstring>

static constexpr float degrees_to_angle = 182.04445f;
static constexpr int bball_scene = 22, batter_state = 1;
static constexpr int bat_bone = 2;
static constexpr std::uint32_t anim_size = 0x1C, key_size = 0x10;
// decomp2: bb_obj.c's batAnims: each character's turns and places, 14 each (the odd motions, then the even)
static constexpr std::uint32_t turn_tables[4] = {0x7A118, 0x7EF48, 0x7CC78, 0x7BAE8};
static constexpr std::uint32_t place_tables[4] = {0x7A2A0, 0x7F0D0, 0x7CE00, 0x7BC70};
static constexpr std::uint32_t lot_eye_anim = 0x7F334, lot_target_anim = 0x7F440; // decomp2: bbLotEye, bbLotTarget

static std::uint32_t be32(const std::vector<std::uint8_t>& b, std::uint32_t at) {
    return static_cast<std::uint32_t>(b[at]) << 24 | static_cast<std::uint32_t>(b[at + 1]) << 16 |
           static_cast<std::uint32_t>(b[at + 2]) << 8 | b[at + 3];
}

static float befloat(const std::vector<std::uint8_t>& b, std::uint32_t at) {
    const std::uint32_t bits = be32(b, at);
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

// decomp2: struct BbAnim, its key lists through the module's pointers
static bool read_anim(const BallparkData& data, std::uint32_t at, BatAnim& out) {
    if (at + anim_size > data.bytes.size()) {
        return false;
    }
    for (std::uint32_t c = 0; c < 3; ++c) {
        const std::uint32_t count = be32(data.bytes, at + 4 + 4 * c);
        const auto keys = data.pointers.find(at + 0x10 + 4 * c);
        out.channels[c].clear();
        if (keys == data.pointers.end() || count == 0) {
            continue;
        }
        if (count > 4096 || keys->second + count * key_size > data.bytes.size()) {
            return false;
        }
        for (std::uint32_t k = 0; k < count; ++k) {
            const std::uint32_t key = keys->second + k * key_size;
            out.channels[c].push_back({befloat(data.bytes, key), befloat(data.bytes, key + 4),
                                       befloat(data.bytes, key + 8), befloat(data.bytes, key + 12)});
        }
    }
    return true;
}

// decomp2: bb_hermite (bb_info.c)
static float hermite(const BatKey& a, const BatKey& b, float time) {
    const float length = 0.033333335f * (b.time - a.time);
    const float t = 1.0f / length * (0.033333335f * (time - a.time));
    const float u = 1.0f - t;
    const float start_weight = (1.0f + 2.0f * t) * (u * u);
    const float start_slope = t * (u * u);
    const float end_slope = -(u * (t * t));
    const float end_weight = (3.0f - 2.0f * t) * (t * t);
    return b.value * end_weight + (end_slope * (b.slope_in * length) +
                                   (a.value * start_weight + start_slope * (a.slope_out * length)));
}

// decomp2: key_value (bb_obj.c)
static float key_value(const std::vector<BatKey>& keys, float time) {
    if (keys.empty() || time > keys.back().time) {
        return 0;
    }
    if (keys.size() == 1) {
        return keys[0].value;
    }
    std::size_t i = 0;
    while (i < keys.size() && time > keys[i].time) {
        ++i;
    }
    if (i == 0) {
        i = 1;
    }
    return hermite(keys[i - 1], keys[i], time);
}

// decomp2: bb_anim_get
Vec3 bat_anim_value(const BatAnim& anim, float time) {
    return {key_value(anim.channels[0], time), key_value(anim.channels[1], time), key_value(anim.channels[2], time)};
}

Mtx bat_in_hand(const BatSide& side, int motion, float frame) {
    const int m = motion >= 0 && motion < bat_motions ? motion : 0;
    const Vec3 turn = bat_anim_value(side.turn[static_cast<std::size_t>(m)], frame);
    const Vec3 place = bat_anim_value(side.place[static_cast<std::size_t>(m)], frame);
    Mtx out = translation({0.1f * place.x, 0.1f * place.y, 0.1f * place.z});
    rotate_z(out, static_cast<std::int16_t>(static_cast<int>(degrees_to_angle * turn.z)));
    rotate_y(out, static_cast<std::int16_t>(static_cast<int>(degrees_to_angle * turn.y)));
    rotate_x(out, static_cast<std::int16_t>(static_cast<int>(degrees_to_angle * turn.x)));
    return out;
}

// the swing motion of the character's bball MAL posed at each whole frame, bone 2 kept
static bool pose_swing(const Disc& disc, int chara, int side, BatSide& out, std::string& error) {
    const std::string name = std::string("ape/") + ape_character_names[chara];
    const std::string scene = ape_scene_names[bball_scene];
    std::vector<std::uint8_t> file;
    std::vector<ApeSkeletonDef> skeletons;
    ApeMotions motions;
    ApeMal mal;
    if (!disc_read(disc, "ape/skel.ska", file, error) || !load_ape_skeletons(file, skeletons, error) ||
        chara >= static_cast<int>(skeletons.size()) || !disc_read(disc, name + "_" + scene + ".mta", file, error) ||
        !load_ape_motions(file, motions, error) || !disc_read(disc, name + "_" + scene + ".mal", file, error) ||
        !load_ape_mal(file, mal, error)) {
        return false;
    }
    const int sub = bat_swing_motion * 2 + side;
    if (batter_state >= static_cast<int>(mal.states.size()) || sub >= mal.states[batter_state].sub_count) {
        error = name + ": no swing";
        return false;
    }
    const ApeMalSub& entry = mal.subs[static_cast<std::size_t>(mal.states[batter_state].first_sub + sub)];
    const int motion = ape_name_index(motions.names, ape_mal_name(mal, entry.motion_name));
    if (motion < 0) {
        error = name + ": no swing motion";
        return false;
    }
    ApeSkeleton skeleton;
    start_skeleton(skeleton, skeletons[static_cast<std::size_t>(chara)]);
    if (skeleton.bones.size() <= bat_bone) {
        error = name + ": no bone 2";
        return false;
    }
    ApeTrack range;
    range.start = entry.first_frame;
    range.loop = entry.loop_frame;
    range.end = entry.last_frame;
    start_motion(skeleton, motions, &range, motion);
    out.first = skeleton.now.start;
    out.last = skeleton.now.end;
    out.speed = entry.speed;
    const int frames = static_cast<int>(out.last) + 1;
    out.hand.clear();
    for (int f = 0; f <= frames; ++f) {
        skeleton.now.frame = static_cast<float>(f);
        skeleton.flags |= 0x10;
        pose_skeleton(skeleton, motions);
        // decomp2: ape_follow_ball's 0.12 down, then the bone
        out.hand.push_back(multiply(translation({0, -0.12f, 0}), skeleton.bones[bat_bone].mtx));
    }
    out.path.clear();
    for (int i = 0; i <= frames * 100; ++i) {
        const Mtx bat = bat_in_hand(out, bat_swing_motion, static_cast<float>(i) / 100);
        out.path.push_back({transform_point(bat, {bat_handle, 0, 0}), transform_point(bat, {bat_tip, 0, 0})});
    }
    // the plate's middle, from where the batter stands
    const Vec3 plate = {side == 0 ? -1.2f : 1.2f, 0, 0};
    float nearest = 1e9f;
    for (int f = static_cast<int>(out.first) + 1; f <= static_cast<int>(out.last); ++f) {
        const Mtx& hand = out.hand[static_cast<std::size_t>(f - 1)];
        const std::array<Vec3, 2>& at = out.path[static_cast<std::size_t>(f * 100)];
        for (int part = 0; part <= 4; ++part) {
            const Vec3 d = transform_point(hand, at[0] + (at[1] - at[0]) * (0.25f * static_cast<float>(part))) - plate;
            const float far = dot(d, d);
            if (far < nearest) {
                nearest = far;
                out.meet = static_cast<float>(f);
            }
        }
    }
    return true;
}

const BatData& bat_data(GameData& data) {
    BatData& bat = data.bat;
    if (bat.read) {
        return bat;
    }
    bat.read = true;
    BallparkData rel;
    std::string error;
    if (!read_ballpark_data(data.discs[1], rel, error)) {
        std::fprintf(stderr, "bat: %s\n", error.c_str());
        return bat;
    }
    if (!read_anim(rel, lot_eye_anim, bat.lot_eye) || !read_anim(rel, lot_target_anim, bat.lot_target)) {
        std::fprintf(stderr, "bat: the draw's camera keys are not as expected\n");
        return bat;
    }
    for (int c = 0; c < 4; ++c) {
        for (int side = 0; side < 2; ++side) {
            BatSide& out = bat.sides[static_cast<std::size_t>(c)][static_cast<std::size_t>(side)];
            for (int m = 0; m < bat_motions; ++m) {
                // decomp2: bb_bat_get_anims: an even motion's is 7 on
                const std::uint32_t n = static_cast<std::uint32_t>(side == 0 ? 7 + m : m);
                if (!read_anim(rel, turn_tables[c] + n * anim_size, out.turn[static_cast<std::size_t>(m)]) ||
                    !read_anim(rel, place_tables[c] + n * anim_size, out.place[static_cast<std::size_t>(m)])) {
                    std::fprintf(stderr, "bat: the keys are not as expected\n");
                    return bat;
                }
            }
            if (!pose_swing(data.discs[1], c, side, out, error)) {
                std::fprintf(stderr, "bat: %s\n", error.c_str());
                return bat;
            }
        }
    }
    bat.ok = true;
    return bat;
}
