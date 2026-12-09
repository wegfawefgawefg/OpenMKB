// A monkey's motion going on: frames, blends, the face and the fingers.
#include "view/monkey.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

const MotionChoice& current_choice(const MotionSet& set, const MonkeyView& view) {
    return motion_choice(set, view.monkey, view.group, view.index);
}

static float pose_frame(const MotionPlayer& player) {
    return static_cast<float>(player.frame) + player.fraction;
}

// the part's first FaceKey in a motion
// decomp: find_part_link
static int first_face_key(const MotionSet& set, int face, int part) {
    while (face != 0 && set.face_keys[face].part != part) {
        face = set.face_keys[face].next_part;
    }
    return face;
}

// decomp: mot_ape_8008A55C
static void step_part(const MotionSet& set, FacePart& part, int frames, int frame) {
    part.last = part.value;
    part.value += part.step;
    const float target = static_cast<float>(part.target);
    bool there;
    if (part.step == 0) {
        there = part.key != 0;
    } else {
        there = part.step < 0 ? part.value < target : part.value >= target;
    }
    if (part.frames_left < 0 && part.key != 0) {
        there = true;
    }
    if (there) {
        part.value = target;
    }
    part.frames_left -= 1;
    if (part.frames_left > 0 || !there) {
        return;
    }
    if (part.key == 0) {
        part.step = 0;
        part.frames_left = 0;
        return;
    }
    // on to the next key; one before here is on the next time round
    const FaceKey& key = set.face_keys[part.key];
    part.kind = key.kind;
    part.target = key.value;
    part.frames_left = key.frame < frame ? frames + key.frame - frame : key.frame - frame;
    part.step = part.frames_left == 0 ? 0
                                      : (static_cast<float>(part.target) - part.value) /
                                            static_cast<float>(part.frames_left);
    part.key = key.next;
}

static void step_parts(const MotionSet& set, MonkeyView& view) {
    for (FacePart& part : view.parts) {
        step_part(set, part, set.motions[view.now.motion].frames, view.now.frame);
    }
}

// decomp: u_start_new_anim_maybe
static void start_motion(const MotionSet& set, MonkeyView& view) {
    const float through = static_cast<float>(view.now.frame) /
                          static_cast<float>(set.motions[view.now.motion].frames);
    view.before_runs = current_choice(set, view).runs_on;
    view.group = view.next_group;
    view.index = view.next_index;
    view.change_waits = false;
    const MotionChoice& choice = current_choice(set, view);

    if (view.before_runs) {
        view.before = view.now;
    } else {
        pose_to_parts(view.bones, view.frozen);
    }
    view.blend = 0;
    view.blend_frames = static_cast<float>(choice.blend_frames);
    view.steps_till_change = choice.blend_frames + 1;
    view.loops = 0;
    view.stop_at_end = false;
    view.stopped = false;
    view.now = {choice.motion, 1, 0, choice.rate};
    view.hand_cue = set.first_hand_cue[choice.motion];

    const int frames = set.motions[choice.motion].frames;
    if (view.before_runs && view.blend_frames > 0) {
        // the two strides take as long as each other while they blend
        const float ratio =
            (static_cast<float>(set.motions[view.before.motion].frames) / view.before.rate) /
            (static_cast<float>(frames) / view.now.rate);
        if (ratio < 1) {
            view.before.rate *= ratio;
        } else {
            view.now.rate /= ratio;
        }
    }
    if (choice.keeps_stride) {
        view.now.frame = std::max(1, static_cast<int>(through * static_cast<float>(frames)));
        if (view.now.frame >= frames) {
            view.now.frame = 1;
        }
    }
    for (int i = 0; i < 5; ++i) {
        FacePart& part = view.parts[i];
        part.frames_left = 0;
        part.key = first_face_key(set, choice.face, i);
        if (part.key != 0) {
            part.step = 0;
        }
        step_part(set, part, frames, 1);
        if (part.key == 0) {
            // back to nothing
            part.step = part.value > 0 ? -2.0f : 2.0f;
            part.target = 0;
        }
    }
}

// decomp: new_ape_stat_motion, ape_request_anim
void change_motion(const MotionSet& set, MonkeyView& view, MotionGroup group, int index) {
    if (view.group == group && view.index == index) {
        return;
    }
    view.next_group = group;
    view.next_index = index;
    if (view.steps_till_change > 0) {
        return;
    }
    if (current_choice(set, view).finishes) {
        view.change_waits = true;
    } else {
        start_motion(set, view);
    }
}

// decomp: u_advance_ape_anim
static void step_now(const MotionSet& set, MonkeyView& view) {
    MotionPlayer& now = view.now;
    now.fraction += now.rate;
    if (now.fraction >= 1) {
        if (view.stopped) {
            now.fraction = 0;
        } else {
            now.frame += static_cast<int>(now.fraction);
            now.fraction -= std::floor(now.fraction);
        }
        step_parts(set, view);
    }
    if (now.frame < set.motions[now.motion].frames) {
        return;
    }
    // the end
    const MotionChoice& choice = current_choice(set, view);
    if (view.stop_at_end) {
        view.stopped = true;
    } else {
        now.frame = choice.loop_frame;
        view.loops += 1;
    }
    if (view.change_waits) {
        start_motion(set, view);
    } else if (!view.stop_at_end) {
        view.hand_cue = set.first_hand_cue[now.motion];
        for (int i = 0; i < 5; ++i) {
            if (view.parts[i].key == 0) {
                view.parts[i].key = first_face_key(set, choice.face, i);
            }
        }
        step_parts(set, view);
    }
}

// decomp: joint_anim_set
static void hand_play(HandPlayer& hand, const HandCue& cue) {
    hand.motion = cue.value;
    hand.frame = 1;
    hand.runs = cue.amount & 1;
    if (!hand.runs) {
        hand.closed = 0;
        hand.closing = 0;
        hand.closing_steps = 0;
    }
}

static void hand_close(HandPlayer& hand, const HandCue& cue) {
    hand.closing_steps = std::max(cue.value - cue.frame, 0);
    if (hand.closing_steps == 0) {
        hand.closed = static_cast<float>(cue.amount);
        hand.closing = 0;
    } else {
        hand.closing =
            (static_cast<float>(cue.amount) - hand.closed) / static_cast<float>(hand.closing_steps);
    }
}

// decomp: u_animate_ape_hands, joint_anim_advance_frame
static void step_hands(const MotionSet& set, MonkeyView& view) {
    HandPlayer& left = view.hands[0];
    HandPlayer& right = view.hands[1];
    while (view.hand_cue >= 0) {
        const HandCue& cue = set.hand_cues[view.hand_cue];
        if (cue.kind == HandCue::end || view.now.frame < cue.frame) {
            break;
        }
        switch (cue.kind) {
        case HandCue::play_right:
            hand_play(right, cue);
            break;
        case HandCue::play_left:
            hand_play(left, cue);
            break;
        case HandCue::play_both:
            hand_play(right, cue);
            hand_play(left, cue);
            break;
        case HandCue::close_right:
            hand_close(right, cue);
            break;
        case HandCue::close_left:
            hand_close(left, cue);
            break;
        case HandCue::close_both:
            hand_close(right, cue);
            hand_close(left, cue);
            break;
        case HandCue::end:
            break;
        }
        view.hand_cue += 1;
    }

    for (HandPlayer& hand : view.hands) {
        const int frames = set.motions[hand.motion].frames;
        if (hand.runs) {
            hand.frame = std::min(hand.frame + 1, static_cast<float>(std::max(frames, 1)));
            continue;
        }
        if (hand.closing_steps > 0) {
            hand.closed += hand.closing;
            hand.closing_steps -= 1;
        }
        hand.frame = 1 + static_cast<float>(frames - 1) * hand.closed / 100;
    }
}

// the blink is 16 steps long and won't come again for 45 more
// decomp: u_something_with_eyes_blinking, draw_eye, draw_aiai_hair
static void step_face(MonkeyView& view) {
    if (view.blink >= 0) {
        view.blink += 1;
        if (view.blink > 60) {
            view.blink = -1;
        }
    } else {
        if ((std::rand() & 0xFF) > 0xFA) {
            view.blink = 0;
        }
    }
    // AiAi's tuft bobs when he isn't going anywhere, and a bob always finishes
    if (view.hair > 0) {
        view.hair = (view.hair + 1) % 45;
    } else if (view.group != MotionGroup::move) {
        view.hair = 1;
    }
}

// decomp: ape_skel_anim_main
void step_motion(const MotionSet& set, MonkeyView& view) {
    view.steps_till_change -= 1;
    step_face(view);
    step_now(set, view);
    pose_body(set, view.monkey, view.now.motion, pose_frame(view.now), view.bones);

    if (view.blend_frames > 0) {
        if (view.before_runs) {
            // the old motion keeps going underneath
            MotionPlayer& before = view.before;
            before.fraction += before.rate;
            if (before.fraction >= 1) {
                before.fraction -= 1;
                before.frame += 1;
            }
            if (before.frame >= set.motions[before.motion].frames) {
                before.frame = current_choice(set, view).loop_frame;
            }
            std::array<Mtx, body_bones> under;
            pose_body(set, view.monkey, before.motion, pose_frame(before), under);
            pose_to_parts(under, view.frozen);
        }
        blend_pose(view.frozen, view.blend / view.blend_frames, view.bones);
        view.blend += 1;
        if (view.blend > view.blend_frames) {
            view.blend_frames = 0;
            view.now.rate = current_choice(set, view).rate;
        }
    }
    step_hands(set, view);
}
