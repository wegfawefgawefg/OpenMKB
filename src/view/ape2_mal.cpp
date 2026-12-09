// An ape's motion state machine: states of sub-entries, each a body motion, asked for by the modes
// and played on the body; and what the face, hands and ears do through each. decomp2: new_ape.c
// (new_ape_stat_motion, g_ape_anim_body), ape_mal.c
#include "view/ape2.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"

#include <algorithm>
#include <cmath>

static constexpr int scene_states_from = 100; // the scene MAL's states are numbered from here
static constexpr std::uint32_t ape_motion_ended = 0x2000;
static constexpr int blink_frames = 14; // decomp2: lbl_1_data_6A8CC

// per scene: whether its apes have its own motion set (else "main"). decomp2: lbl_1_data_65AF8
static int scene_set(int scene) {
    static constexpr int sets[] = {0,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  12, 1,  14,
                                   15, 16, 17, 18, 19, 20, 21, 22, 23, 1,  25, 26, 27, 28, 29,
                                   30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42};
    return scene >= 0 && scene < static_cast<int>(std::size(sets)) ? sets[scene] : 1;
}

// a state, and where its sub-entries' places start in Ape::sub_flags. decomp2: fn_1_1157E4
static const ApeMalState* find_state(const ApeCharacter& files, int index, const ApeMal*& mal,
                                     int& slot, int& first_sub) {
    const int common = static_cast<int>(files.common.states.size());
    if (index >= 0 && index < common) {
        mal = &files.common;
        slot = index;
        first_sub = files.common.states[index].first_sub;
        return &files.common.states[index];
    }
    const int own = index - scene_states_from;
    if (own >= 0 && own < static_cast<int>(files.own.states.size())) {
        mal = &files.own;
        slot = common + own;
        first_sub = static_cast<int>(files.common.subs.size()) + files.own.states[own].first_sub;
        return &files.own.states[own];
    }
    return nullptr;
}

// the sub-entry it is in, as a place in Ape::sub_flags; -1 none. decomp2: g_get_ape_flag
static int current_sub(const Ape& ape, const ApeCharacter& files) {
    const ApeMal* mal;
    int slot, first;
    const ApeMalState* state = find_state(files, ape.state, mal, slot, first);
    if (state == nullptr || ape.state_sub[slot] >= state->sub_count) {
        return -1;
    }
    return first + ape.state_sub[slot];
}

static const ApeMalSub& sub_at(const ApeCharacter& files, int sub) {
    const int common = static_cast<int>(files.common.subs.size());
    return sub < common ? files.common.subs[sub] : files.own.subs[sub - common];
}

// decomp2: g_get_ape_flag
std::uint16_t* ape_sub_flags(Ape& ape, const ApeCharacter& files) {
    const int sub = current_sub(ape, files);
    return sub >= 0 ? &ape.sub_flags[sub] : nullptr;
}

// decomp2: load_ape, g_ape_anim_unk3
void start_ape(Ape& ape, const ApeCharacter& files, int shirt) {
    ape = {};
    ape.used = true;
    ape.chara = files.chara;
    ape.shirt = shirt;
    start_skeleton(ape.body, files.skeleton);
    ape.state_sub.assign(files.common.states.size() + files.own.states.size(), 0);
    for (const ApeMalSub& sub : files.common.subs) {
        ape.sub_flags.push_back(sub.flags);
    }
    for (const ApeMalSub& sub : files.own.subs) {
        ape.sub_flags.push_back(sub.flags);
    }
    start_motion(ape.body, files.body, nullptr, files.sub_motion.empty() ? 0 : files.sub_motion[0]);
    // decomp2: load_ape (g_init_skeleton_animation(.., 0, 0) on each; the left hand mirrored)
    if (!files.face_skeleton.bones.empty() && !files.face_motions.motions.empty()) {
        start_skeleton(ape.face_bones, files.face_skeleton);
        start_motion(ape.face_bones, files.face_motions, nullptr, 0);
    }
    const ApeSkeletonDef* hands[2] = {&files.left_hand_skeleton, &files.right_hand_skeleton};
    for (int side = 0; side < 2; ++side) {
        if (!hands[side]->bones.empty() && !files.hand_motions.motions.empty()) {
            start_skeleton(ape.hand_bones[side], *hands[side]);
            start_motion(ape.hand_bones[side], files.hand_motions, nullptr, 0);
        }
    }
    if (!ape.hand_bones[0].bones.empty()) {
        // decomp2: s_handlMirror: each bone its own keys, turned the other way about x and y
        for (std::size_t i = 0; i < ape.hand_bones[0].bones.size(); ++i) {
            ape.hand_bones[0].mirror.push_back({0x18, {0, 0, 0}, static_cast<std::uint16_t>(i)});
        }
        ape.hand_bones[0].flags |= 2;
    }
    if (!files.tail_skeleton.bones.empty() && !files.tail_motions.motions.empty()) {
        start_skeleton(ape.tail_bones, files.tail_skeleton);
        start_motion(ape.tail_bones, files.tail_motions, nullptr, 0);
    }
    ape.now_state = -1;
    ape.now_sub = -1;
    ape.luck = static_cast<std::uint32_t>(files.chara * 7919 + shirt * 104729 + 1);
}

// decomp2: fn_1_1132D0 (new_ape_stat_motion without the speed)
void ape_ask(Ape& ape, const ApeCharacter& files, int scene, int state, int sub) {
    const ApeMal* mal;
    int slot, first;
    bool fallback;
    if (scene_set(scene) == 0) {
        ape.ask_scene = 0;
        ape.ask_state = state;
        ape.ask_sub = sub;
        const ApeMalState* entry = find_state(files, state, mal, slot, first);
        fallback = state >= static_cast<int>(files.common.states.size()) || entry == nullptr ||
                   entry->sub_count <= sub;
    } else {
        ape.ask_scene = scene;
        ape.ask_state = state + scene_states_from;
        ape.ask_sub = sub;
        const ApeMalState* entry = find_state(files, ape.ask_state, mal, slot, first);
        fallback = state >= static_cast<int>(files.own.states.size()) || entry == nullptr ||
                   entry->sub_count <= sub;
    }
    if (fallback) {
        ape.ask_scene = 0;
        ape.ask_state = 7;
        ape.ask_sub = 2;
    }
}

// decomp2: fn_1_11355C
void ape_set_speed(Ape& ape, float speed) {
    ape.body.speed = speed;
}

// decomp2: fn_1_1135E8
float ape_frame(const Ape& ape) {
    return ape.body.now.frame;
}

// decomp2: fn_1_11360C
void ape_ask_frame(Ape& ape, float frame) {
    ape.ask_frame = frame;
}

// decomp2: fn_1_113768
void ape_ask_blend(Ape& ape, float frames) {
    ape.ask_blend = frames;
}

// decomp2: fn_1_113614
float ape_motion_frames(const Ape& ape, const ApeCharacter& files, int scene, int state, int sub) {
    (void)ape;
    return static_cast<float>(ape_state_frames(files.body, files.common, files.own, scene, state, sub));
}

// decomp2: fn_1_11465C
bool ape_in_state(const Ape& ape, int scene, int state) {
    if (scene_set(scene) != 0) {
        return ape.now_state == state + scene_states_from;
    }
    return ape.now_state == state;
}

// decomp2: fn_1_1146A4
bool ape_in_sub(const Ape& ape, int sub) {
    return ape.now_sub == sub;
}

// decomp2: g_init_some_handl_component_stuff
void ape_set_mirror_table(Ape& ape, std::span<const std::uint32_t> table) {
    ape.body.mirror.clear();
    for (std::size_t i = 0; i + 1 < table.size(); i += 2) {
        const std::uint32_t a = table[i];
        ape.body.mirror.push_back({static_cast<std::uint8_t>(a >> 24),
                                   {static_cast<std::int8_t>(a >> 16), static_cast<std::int8_t>(a >> 8),
                                    static_cast<std::int8_t>(a)},
                                   static_cast<std::uint16_t>(table[i + 1] >> 16)});
    }
}

void ape_set_mirrored(Ape& ape, bool mirrored) {
    if (mirrored) {
        ape.body.flags |= 2;
    } else {
        ape.body.flags &= ~2;
    }
}

// decomp2: g_set_ape_dance_state1
static void start_state(Ape& ape, const ApeCharacter& files, int index, int sub) {
    const ApeMal* mal;
    int slot, first;
    const ApeMalState* state = find_state(files, index, mal, slot, first);
    if (state == nullptr || sub >= state->sub_count) {
        return;
    }
    ape.state = index;
    ape.state_sub[slot] = static_cast<std::uint16_t>(sub);
    const int at = first + sub;
    const ApeMalSub& entry = sub_at(files, at);
    const std::uint16_t flags = ape.sub_flags[at];
    ApeTrack range;
    range.start = entry.first_frame;
    range.loop = entry.loop_frame;
    range.end = entry.last_frame;
    change_motion(ape.body, files.body, range, files.sub_motion[at], entry.blend, flags & 3);
    ape.body.speed = entry.speed;
    if (flags & 0x10) {
        ape.body.now.flags |= 1;
    }
}

// decomp2: g_set_ape_dance_state2
static void ask_state(Ape& ape, const ApeCharacter& files, int index, int sub) {
    const ApeMal* mal;
    int slot, first;
    if (find_state(files, index, mal, slot, first) == nullptr) {
        return;
    }
    if (index == ape.state && ape.state_sub[slot] == sub) {
        return;
    }
    const int current = current_sub(ape, files);
    if (current >= 0 && (ape.sub_flags[current] & 8)) {
        if (ape.body.now.flags & 1) {
            if (!(ape.body.now.flags & 2)) {
                return;
            }
        } else if (ape.body.now.loops == 0) {
            return;
        }
    }
    start_state(ape, files, index, sub);
}

// a track's keys around the body's frame. decomp2: g_some_ape_anim_func2, fn_1_1175A0
static void keys_around(const Ape& ape, const ApeCharacter& files, int slot, ApeMalKey& before,
                        ApeMalKey& after, bool& found) {
    found = false;
    const int sub = current_sub(ape, files);
    if (sub < 0) {
        return;
    }
    const bool own = ape.state >= static_cast<int>(files.common.states.size());
    const ApeMal& mal = own ? files.own : files.common;
    const ApeMalSub& entry = sub_at(files, sub);
    if (slot >= mal.slots) {
        return;
    }
    const ApeMalTrack& track = mal.tracks[entry.first_track + slot];
    if (track.count == 0) {
        return;
    }
    const std::uint16_t frame = static_cast<std::uint16_t>(static_cast<int>(ape.body.now.frame));
    int i = 0;
    while (i < track.count && !(frame < mal.keys[track.first + i].frame)) {
        ++i;
    }
    after = mal.keys[track.first + (i == track.count ? 0 : i)];
    before = mal.keys[track.first + (i == 0 ? track.count : i) - 1];
    found = true;
}

// decomp2: fn_1_117018
static void step_machine(Ape& ape, const ApeCharacter& files) {
    pose_skeleton(ape.body, files.body);
    for (int slot = 0; slot < 5; ++slot) {
        ApeMalKey before{}, after{};
        bool found;
        keys_around(ape, files, slot, before, after, found);
        if (!(ape.key_before[slot].flags & 4)) {
            ape.key_before[slot] = before;
        }
        ape.key_after[slot] = after;
    }
}

// decomp2: g_ape_anim_unk4
static ApeSlot slot_now(const Ape& ape, int slot) {
    const ApeMalKey& before = ape.key_before[slot];
    const ApeMalKey& after = ape.key_after[slot];
    ApeSlot out;
    out.from = before.value;
    out.to = after.value;
    float length = static_cast<float>(after.frame - before.frame);
    if (length == 0.0f) {
        length = 1;
    }
    out.t = (ape.body.now.frame - before.frame) / length;
    if (out.from == out.to) {
        const float w = before.weight;
        out.t = (w + out.t * (after.weight - w)) / 10000.0f;
    }
    out.flags = after.flags;
    return out;
}

// an ear's angle, at most 3 degrees a step from where it was while the body blends
static float ear_angle(const Ape& ape, float old, float t) {
    float angle = 100.0f * t;
    if (ape.body.blend_time < ape.body.blend_length && std::fabs(old - angle) > 3.0f) {
        angle = old > angle ? old - 3.0f : old + 3.0f;
    }
    return angle;
}

// the high details' face, tail and hands from slots 0-3. decomp2: g_ape_anim_body (lod < 2)
static void pose_parts(Ape& ape, const ApeCharacter& files) {
    if (!ape.face_bones.bones.empty()) {
        // the expressions are poses 10 frames apart
        const ApeSlot slot = slot_now(ape, 0);
        const ApeSlot& was = ape.face_shown;
        if (was.from != slot.from || was.to != slot.to || was.t != slot.t) {
            const float from = slot.from == slot.to ? 0.0f : static_cast<float>(static_cast<std::uint16_t>(slot.from * 10));
            pose_skeleton_between(ape.face_bones, files.face_motions, from,
                                  static_cast<float>(static_cast<std::uint16_t>(slot.to * 10)), slot.t);
        }
        ape.face_shown = slot;
    }
    if (!ape.tail_bones.bones.empty()) {
        const ApeSlot slot = slot_now(ape, 3);
        if (ape.tail_motion != slot.to) {
            start_motion(ape.tail_bones, files.tail_motions, nullptr,
                         slot.to != 0 ? static_cast<int>(slot.to - 1) : files.tail_default);
            ape.tail_motion = slot.to;
            ape.tail_flags = slot.flags;
        }
        if (ape.tail_flags & 2) {
            pose_skeleton(ape.tail_bones, files.tail_motions);
        } else {
            pose_skeleton_between(ape.tail_bones, files.tail_motions, 0, 100, slot.t);
        }
    }
    for (int side = 0; side < 2; ++side) {
        ApeSkeleton& hand = ape.hand_bones[static_cast<std::size_t>(side)];
        if (hand.bones.empty()) {
            continue;
        }
        const ApeSlot slot = slot_now(ape, 1 + side);
        const ApeSlot& was = ape.hands_shown[static_cast<std::size_t>(side)];
        std::uint32_t& motion = ape.hand_motion[static_cast<std::size_t>(side)];
        std::uint16_t& flags = ape.hand_flags[static_cast<std::size_t>(side)];
        if (was.to != slot.to || was.flags != slot.flags || was.t != slot.t || (flags & 2)) {
            if (motion != slot.to) {
                start_motion(hand, files.hand_motions, nullptr,
                             slot.to != 0 ? static_cast<int>(slot.to - 1) : files.closed_hand);
                motion = slot.to;
                flags = slot.flags;
            }
            if (flags & 2) {
                pose_skeleton(hand, files.hand_motions);
            } else {
                pose_skeleton_between(hand, files.hand_motions, 0, 100, slot.t);
            }
        }
        ape.hands_shown[static_cast<std::size_t>(side)] = slot;
        motion = slot.to;
        flags = slot.flags;
    }
}

// decomp2: g_ape_anim_body (ape_skel_anim_main)
void step_ape(Ape& ape, const ApeCharacter& files) {
    ape.last_bones.clear();
    for (const ApeBone& bone : ape.body.bones) {
        ape.last_bones.push_back(bone.mtx);
    }
    if (!ape.used || ape.body.bones.empty() || files.body.motions.empty()) {
        return;
    }
    // the body motion has ended
    if (tiny + (ape.body.now.frame + ape.body.now.step) >= ape.body.now.frames) {
        ape.flags |= ape_motion_ended;
    }
    const bool blending = ape.body.blend_time < ape.body.blend_length;
    if ((!blending || ape.ask_blend != -1.0f) && (ape.ask_state != ape.now_state || ape.ask_sub != ape.now_sub)) {
        ask_state(ape, files, ape.ask_state, ape.ask_sub);
        if (ape.now_state == -1 && ape.now_sub == -1) {
            ape_ask_blend(ape, 0);
        }
        ape.flags &= ~ape_motion_ended;
        ape.scene = ape.ask_scene;
        ape.now_state = ape.state;
        const ApeMal* mal;
        int slot, first;
        ape.now_sub = find_state(files, ape.state, mal, slot, first) ? ape.state_sub[slot] : 0;
    }
    if (ape.ask_blend >= 0) {
        ape.body.blend_time = 0;
        ape.body.blend_length = ape.ask_blend;
        ape.ask_blend = -1;
    }
    if (ape.ask_frame >= 0) {
        ape.body.now.frame = ape.ask_frame;
        ape.ask_frame = -1;
    }
    ape.body.flags |= 0x10;
    step_machine(ape, files);
    ape.body.flags &= ~0x10;

    // the parts
    pose_parts(ape, files);
    ape.face = static_cast<int>(slot_now(ape, 0).to);
    ape.hands[0] = slot_now(ape, 1);
    ape.hands[1] = slot_now(ape, 2);
    ape.ears[0] = ear_angle(ape, ape.ears[0], slot_now(ape, 3).t);
    ape.ears[1] = ear_angle(ape, ape.ears[1], slot_now(ape, 4).t);
    // blinks: one in two seconds' frames a frame
    ape.luck = ape.luck * 1103515245u + 12345u;
    if (ape.blink == 0 && (ape.luck >> 16) % 120 == 0) {
        ape.blink = blink_frames;
    } else if (ape.blink > 0) {
        --ape.blink;
    }
    advance_skeleton(ape.body);
}

static Vec3 look_unit(Vec3 v) {
    const float size = length(v);
    return size > 0 ? v * (1 / size) : v;
}

// decomp2: ape_lod.c ape_face_dir (the turn halved, as game 1's monkey.cpp turn_head has it)
void ape_face_dir(Ape& ape, const ApeCharacter& files, Vec3& look, bool& look_rest, const Mtx& turn, Vec3 ape_pos,
                  Vec3 point) {
    if (ape.body.bones.size() < 4) {
        return;
    }
    const std::uint16_t* sub = ape_sub_flags(ape, files);
    const bool looks = sub && (*sub & 4);
    if (!looks && look_rest) {
        look = {0, 0, -1};
        return;
    }
    const Mtx head = multiply(turn, ape.body.bones[3].mtx);
    Mtx neck = multiply(turn, ape.body.bones[2].mtx);
    rotate_z(neck, 0x4000);
    rotate_y(neck, 0x4000);
    Vec3 dir = look_unit(inverse_vector(neck, point - ape_pos));
    const bool out_of_view = dir.z > 0.8f;
    if (looks) {
        look_rest = false;
    }
    if (out_of_view || !looks) {
        dir = inverse_vector(neck, transform_vector(head, {1, 0, 0}));
    } else if (dir.z > -0.09f) {
        dir = look;
    }
    dir.y = std::clamp(dir.y, -0.3f, 0.4f);
    const float cosine = dot(look_unit(dir), look_unit(look));
    if (cosine > 0.996f || look_rest) {
        look = dir;
        if (!looks) {
            look_rest = true;
        }
    } else {
        const float angle = std::min((looks ? 5.0f : 8.0f) * (0.4f + 0.8f * std::sqrt(std::max(0.0f, 1 - cosine * cosine))), 6.0f);
        const Quat step = quat_from_axis(look_unit(cross(look, look_unit(dir))), degrees(angle / 2));
        look = transform_vector(to_mtx(step), look);
    }
    look = look_unit(look);
    const Vec3 wanted = look_unit(inverse_vector(head, transform_vector(neck, look)));
    ape.body.bones[3].mtx = multiply(ape.body.bones[3].mtx, to_mtx(quat_between({1, 0, 0}, wanted)));
}
