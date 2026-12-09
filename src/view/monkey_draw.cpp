#include "math/trig.hpp"
#include "view/monkey_models.hpp"

#include <algorithm>

// the skeleton's bones that the body model's are
// decomp: u_animMatrixIdxToJointIdx
static constexpr int model_bones[] = {1, 5, 7, 8, 12, 13, 16, 18, 19, 21, 22, 23, 24, 26, 27};
static constexpr int skin_bone_count = 15;
static constexpr int right_hand_bone = 15;

static Mtx between(const Mtx& a, const Mtx& b, float part) {
    Mtx out;
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 4; ++column) {
            out.m[row][column] = a.m[row][column] + (b.m[row][column] - a.m[row][column]) * part;
        }
    }
    return out;
}

static ModelId shirt_model(const MonkeyFile& file, int number, int shirt) {
    if (shirt > 0) {
        const auto found = std::lower_bound(file.coloured.begin(), file.coloured.end(), number);
        if (found != file.coloured.end() && *found == number) {
            number = file.model_count + (shirt - 1) * static_cast<int>(file.coloured.size()) +
                     static_cast<int>(found - file.coloured.begin());
        }
    }
    return file.first + number;
}

// the eyes' models through a blink
// decomp: s_eyeModelIDs
static int eye_model(Monkey monkey, bool far, int blink) {
    static constexpr int models[2][monkey_count][8] = {{{6, 7, 8, 9, 10, 11, 12, 13},
                                                        {6, 7, 8, 9, 10, 11, 12, 13},
                                                        {14, 6, 0, 1, 2, 3, 4, 5},
                                                        {2, 9, 10, 11, 12, 13, 14, 15}},
                                                       {{18, 3, 9, 10, 11, 12, 16, 17},
                                                        {16, 3, 8, 9, 10, 11, 12, 14},
                                                        {16, 3, 6, 7, 8, 9, 12, 14},
                                                        {3, 11, 18, 19, 20, 21, 22, 23}}};
    int step = 0;
    if (blink >= 0 && blink < 16) {
        step = blink < 8 ? blink : 15 - blink;
    }
    return models[far][static_cast<int>(monkey)][step];
}

// eyes squeezed shut in a smile; AiAi has none
// decomp: lbl_801C6ABC, lbl_801C6AFC, lbl_801C6B3C
static int smiling_eye_model(Monkey monkey, int value) {
    static constexpr int meemee[] = {6, 6, 8, 9, 10, 14};
    static constexpr int baby[] = {14, 6, 0, 1, 2, 7};
    static constexpr int gongon[] = {2, 10, 11, 12, 16, 17, 18, 18, 19};
    switch (monkey) {
    case Monkey::aiai:
        return -1;
    case Monkey::meemee:
        return meemee[std::min(value, 5)];
    case Monkey::baby:
        return baby[std::min(value, 5)];
    case Monkey::gongon:
        return gongon[std::min(value, 8)];
    }
    return -1;
}

static Expression expression_of(int kind) {
    switch (kind) {
    case 0:
    case 6:
        return Expression::smile;
    case 1:
        return Expression::angry;
    case 5:
        return Expression::upset;
    default:
        return Expression::afraid;
    }
}

// what a head is drawn as
struct Face {
    int head = -1; // of MonkeyModels::faces; -1 for the plain head
    int eyes = -1; // in place of the blinking ones
};

// decomp: draw_head
static Face face_now(const MonkeyView& view, bool far, int shirt) {
    Face face;
    const FacePart& part = view.parts[0];
    if (part.value < 0.5f) {
        return face;
    }
    const Expression expression = expression_of(part.kind);
    const int step =
        std::clamp(static_cast<int>(part.value / 16 * face_steps + 0.5f), 1, face_steps);
    face.head = face_model(far, view.monkey, expression, step - 1, shirt);
    const bool shuts = part.kind == 0 || (part.kind == 6 && view.monkey == Monkey::baby);
    if (shuts && !far) {
        face.eyes = smiling_eye_model(view.monkey, static_cast<int>(part.value));
    }
    return face;
}

// decomp: draw_ear
static float ear_degrees(const MonkeyView& view, bool right, std::uint32_t tick, float part) {
    const bool twitches =
        view.group == MotionGroup::move || (view.group == MotionGroup::idle && view.index != 5);
    if (!twitches) {
        const FacePart& ear = view.parts[right ? 4 : 3];
        return ear.last + (ear.value - ear.last) * part;
    }
    // once round in 16 steps, then 48 of nothing; between the last step and this one
    const float at = static_cast<float>((tick - 1) % 64) + part;
    const float swing = at < 16 ? 10 * sine(static_cast<int>(at * 4096)) : 0.0f;
    return right ? -swing : swing;
}

// decomp: u_draw_ape_transformed
static int push_body_bones(const std::array<Mtx, body_bones>& bones, Monkey monkey, Scene& scene) {
    static constexpr float toe_degrees[monkey_count] = {23, 21.1f, 22, 21.5f};
    const int first = static_cast<int>(scene.bones.size());
    for (int i = 0; i < skin_bone_count; ++i) {
        Mtx bone = bones[model_bones[i]];
        const bool toe = i == 10 || i == 14;
        if (toe || i == 9 || i == 13) {
            rotate_z(bone, 0x2FA4);
        }
        if (toe) {
            rotate_z(bone, degrees(toe_degrees[static_cast<int>(monkey)]));
        }
        scene.bones.push_back(bone);
    }
    return first;
}

static int push_hand_bones(const MotionSet& set, const MonkeyView& view, bool right, Scene& scene) {
    const HandPlayer& hand = view.hands[right ? 1 : 0];
    std::array<Mtx, hand_bones> bones;
    pose_hand(set, view.monkey, right, hand.motion, hand.frame, bones);
    const int first = static_cast<int>(scene.bones.size());
    scene.bones.push_back(bones[0]); // the model's first two are both the wrist
    scene.bones.insert(scene.bones.end(), bones.begin(), bones.end());
    return first;
}

// decomp: mot_ape_8008CAAC
void draw_monkey(const MonkeyModels& models, const MotionSet& set, const MonkeyView& view,
                 const MonkeyLook& look, float part, Scene& scene) {
    const bool far = look.detail >= 2;
    const MonkeyFile& file = models.files[static_cast<int>(view.monkey)][far];
    const MonkeyBody& body = monkey_bodies[static_cast<int>(view.monkey)][look.detail];
    const Face face = face_now(view, far, look.shirt);

    // this frame's pose
    std::array<Mtx, body_bones> bones;
    for (int i = 0; i < body_bones; ++i) {
        bones[i] = between(view.last_bones[i], view.bones[i], part);
    }
    // feet near the bottom of the ball
    const Mtx facing = between(to_mtx(view.last_facing), to_mtx(view.facing), part);
    Mtx place = translation(look.ball_pos);
    scale(place, {look.size, look.size, look.size});
    translate(place, transform_vector(facing, {0, -0.12f, 0}));
    place = multiply(place, facing);

    ModelDraw draw;
    draw.colour = look.tint;
    draw.colour.a = look.opacity * look.tint.a;
    draw.add = look.glow;
    draw.sort = draw.colour.a < 1 ? Sort::all : Sort::none;

    // what it holds. decomp: DRAW_CLUB (mini_golf.c)
    if (look.held >= 0) {
        draw.model = look.held;
        draw.transform = multiply(place, bones[right_hand_bone]);
        scale(draw.transform, {0.1f, 0.1f, 0.1f});
        draw.transform = multiply(draw.transform, look.held_at);
        scene.models.push_back(draw);
    }

    for (int i = 0; i < body.part_count; ++i) {
        const BodyPart& piece = body.parts[i];
        draw.transform = multiply(place, bones[piece.bone]);
        translate(draw.transform, piece.place);
        draw.first_bone = -1;
        int number = piece.model;
        switch (piece.kind) {
        case PartKind::still:
            break;
        case PartKind::head:
            if (face.head >= 0) {
                scale(draw.transform, {0.1f, 0.1f, 0.1f});
                draw.model = models.faces + face.head;
                scene.models.push_back(draw);
                continue;
            }
            break;
        case PartKind::eyes:
            number = face.eyes >= 0 ? face.eyes : eye_model(view.monkey, far, view.blink);
            break;
        case PartKind::hair:
            number += view.hair;
            break;
        case PartKind::left_hand:
        case PartKind::right_hand:
            draw.first_bone = push_hand_bones(set, view, piece.kind == PartKind::right_hand, scene);
            break;
        case PartKind::left_ear:
        case PartKind::right_ear:
            rotate_z(draw.transform,
                     degrees(ear_degrees(view, piece.kind == PartKind::right_ear, look.tick, part)));
            break;
        }
        draw.model = shirt_model(file, number, look.shirt);
        scene.models.push_back(draw);
    }

    draw.transform = place;
    draw.first_bone = push_body_bones(bones, view.monkey, scene);
    draw.model = shirt_model(file, body.model, look.shirt);
    scene.models.push_back(draw);
}
