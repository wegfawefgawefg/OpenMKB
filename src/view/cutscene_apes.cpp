// A scene's apes: loaded by name, their motions started by name, drawn where their joints are.
// decomp2: scnplay.c SCNOBJ_APE, SCNOBJ_MOTION, SCNOBJ_INSTANCE ("SARU"); mot_ape_main_loop.c
// g_load_ape_variant0, fn_1_1141D8, fn_1_1145B8
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/cutscene.hpp"

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

// decomp2: scnplay.c charaNames, in chara_names' order
static constexpr const char* scene_chara_names[] = {
    "APE", "GAL", "KID", "GOR", "MAD", "KOB", "YGM", "YGW", "ODM", "ODW", "MADSPA", "MADFRG",
    "MADNKD", "ROB", "WHALE", "MADCRS", "KOBSPA",
};
static_assert(std::size(scene_chara_names) == ape_characters);

// the detail an ape object asks for (its parameter): the four have all four on the disc, the robot
// only its low, the rest only their high
static int scene_ape_detail(int chara, int asked) {
    if (chara <= 3) {
        return asked >= 0 && asked <= 3 ? asked : 2;
    }
    return chara == 13 ? 2 : 0;
}
// decomp2: scnplay_init_obj: st->apeScene + 0x1B
static constexpr int first_scene_set = 27;

static int character_for(Cutscene& cutscene, const Disc& disc, Renderer& renderer, int chara, int set, int detail) {
    for (std::size_t i = 0; i < cutscene.characters.size(); ++i) {
        const CutsceneCharacter& had = cutscene.characters[i];
        if (had.chara == chara && had.files.scene == set && had.files.detail == detail) {
            return static_cast<int>(i);
        }
    }
    CutsceneCharacter& made = cutscene.characters.emplace_back();
    made.chara = chara;
    load_ape_character(made.files, disc, renderer, chara, set, detail, false);
    return static_cast<int>(cutscene.characters.size()) - 1;
}

void start_cutscene_apes(Cutscene& cutscene, const Disc& disc, Renderer& renderer) {
    cutscene.apes.clear();
    const SceneDef& def = cutscene_scene(cutscene);
    const int set = first_scene_set + def.ape_scene;
    for (std::size_t i = 0; i < def.objects.size(); ++i) {
        const SceneObject& object = def.objects[i];
        if (object.kind != SceneObjectKind::ape) {
            continue;
        }
        int chara = 0;
        for (int c = 0; c < ape_characters; ++c) {
            if (object.name == scene_chara_names[c]) {
                chara = c;
            }
        }
        CutsceneObject& made = cutscene.objects[i];
        made.character = character_for(cutscene, disc, renderer, chara, set, scene_ape_detail(chara, object.param));
        const ApeCharacter& files = cutscene.characters[static_cast<std::size_t>(made.character)].files;
        made.ape = static_cast<int>(cutscene.apes.size());
        Ape& ape = cutscene.apes.emplace_back();
        if (files.first >= 0) {
            start_ape(ape, files, 0);
        }
    }
}

// the scene MAL's state-0 sub-entry of that name, -1 none. decomp2: fn_1_1145B8
static int motion_named(const ApeCharacter& files, const std::string& name) {
    if (files.own.states.empty()) {
        return -1;
    }
    const ApeMalState& state = files.own.states[0];
    for (int i = 0; i < state.sub_count; ++i) {
        const std::size_t sub = static_cast<std::size_t>(state.first_sub + i);
        if (sub < files.own.subs.size() && ape_mal_name(files.own, files.own.subs[sub].motion_name) == name) {
            return i;
        }
    }
    return -1;
}

static Vec3 unit(Vec3 v) {
    const float size = length(v);
    return size > 0 ? v * (1 / size) : v;
}

// a ball's turn: rolled by how far its ape moved, or the joint's. decomp2: scnplay_tick_obj
// SCNOBJ_BALL, g_math_unk8 (a ball of radius half its size rolled along the floor)
static void roll_ball(CutsceneObject& ball, bool rolls, const SceneJointPose& pose, Vec3 ape_pos) {
    ball.last_roll = ball.roll;
    if (rolls) {
        const Vec3 move = ape_pos - ball.last_pos;
        const float radius = 0.5f * pose.size.x;
        const float moved = std::min(length(move), 3.14159265f * radius - 1.1920929e-07f);
        if (moved > 0 && radius > 0) {
            const Vec3 axis = unit(cross(move, {0, 1, 0}));
            const Quat step = quat_from_axis(axis, static_cast<Angle>(-static_cast<int>(65536.0f * (0.15915494f * moved / radius))));
            Quat turned = to_quat(multiply(to_mtx(step), to_mtx(ball.roll)));
            normalize(turned);
            ball.roll = turned;
        }
    } else {
        ball.roll = to_quat(pose.turn);
    }
    ball.last_pos = ape_pos;
}

// decomp2: scnplay.c partNames/partFlags, texNames/texFlags: the bits a PARTS or TEXTURES object
// sets on its ape while it is on
static std::uint32_t part_bit(const SceneObject& object) {
    static constexpr std::pair<const char*, std::uint32_t> parts[] = {
        {"EYEGRASS", 2}, {"BUTTON", 4}, {"COIL00", 0x10}, {"COIL01", 0x10}, {"BACKPACKFUTA", 8}};
    static constexpr std::pair<const char*, std::uint32_t> textures[] = {{"COLONY", 2}, {"JUNGLE", 4}, {"SPACE", 8}};
    if (object.kind == SceneObjectKind::part) {
        for (const auto& [name, bit] : parts) {
            if (object.name == name) {
                return bit;
            }
        }
    } else {
        for (const auto& [name, bit] : textures) {
            if (object.name == name) {
                return bit;
            }
        }
    }
    return 0;
}

void step_cutscene_apes(Cutscene& cutscene) {
    const SceneDef& def = cutscene_scene(cutscene);
    // PARTS and TEXTURES: as one turns on, its bit goes on its ape; off as it turns off.
    // decomp2: scnplay_tick_obj SCNOBJ_PARTS, SCNOBJ_TEX
    for (std::size_t i = 0; i < def.objects.size(); ++i) {
        const SceneObject& object = def.objects[i];
        const CutsceneObject& made = cutscene.objects[i];
        if ((object.kind != SceneObjectKind::part && object.kind != SceneObjectKind::textures) || made.link < 0) {
            continue;
        }
        const CutsceneObject& owner = cutscene.objects[static_cast<std::size_t>(made.link)];
        if (owner.ape < 0) {
            continue;
        }
        Ape& ape = cutscene.apes[static_cast<std::size_t>(owner.ape)];
        std::uint32_t& bits = object.kind == SceneObjectKind::part ? ape.hidden_parts : ape.textures;
        if (made.flags & 2) {
            bits |= part_bit(object);
        } else if (made.flags & 4) {
            bits &= ~part_bit(object);
        }
    }
    // MOTION: as it turns on, its ape starts it. decomp2: fn_1_1141D8 (its three forced facings are
    // left out)
    for (std::size_t i = 0; i < def.objects.size(); ++i) {
        const CutsceneObject& object = cutscene.objects[i];
        if (def.objects[i].kind != SceneObjectKind::motion || !(object.flags & 2) || object.link < 0) {
            continue;
        }
        const CutsceneObject& owner = cutscene.objects[static_cast<std::size_t>(object.link)];
        if (owner.ape < 0) {
            continue;
        }
        const ApeCharacter& files = cutscene.characters[static_cast<std::size_t>(owner.character)].files;
        const int sub = motion_named(files, def.objects[i].name);
        ape_ask(cutscene.apes[static_cast<std::size_t>(owner.ape)], files, files.scene, 0, sub < 0 ? 0 : sub);
        // three motions start with the head already turned. decomp2: fn_1_1141D8 FORCE_FACE_DIR
        CutsceneObject& ape_object = cutscene.objects[static_cast<std::size_t>(object.link)];
        if (files.scene == 30 && sub == 3 && files.chara == 0) {
            ape_object.look = {0.009232f, -0.338064f, -0.941078f};
        } else if (files.scene == 30 && sub == 1 && files.chara == 4) {
            ape_object.look = {0.480069f, -0.351745f, -0.803623f};
        } else if (files.scene == 31 && sub == 12 && files.chara == 0) {
            ape_object.look = {0.31503f, -0.243232f, -0.917385f};
        }
    }
    // decomp2: g_ape_anim_body, every step
    for (std::size_t i = 0; i < def.objects.size(); ++i) {
        const CutsceneObject& object = cutscene.objects[i];
        if (object.ape < 0) {
            continue;
        }
        Ape& ape = cutscene.apes[static_cast<std::size_t>(object.ape)];
        if (ape.used) {
            step_ape(ape, cutscene.characters[static_cast<std::size_t>(object.character)].files);
        }
    }
    // the objects after the apes: balls, looks. decomp2: scnplay_tick_obj SCNOBJ_BALL, SCNOBJ_LOOK
    const float frame = static_cast<float>(cutscene.frame);
    for (std::size_t i = 0; i < def.objects.size(); ++i) {
        CutsceneObject& object = cutscene.objects[i];
        if (object.link < 0) {
            continue;
        }
        const SceneJointPose pose = pose_scene_joint(cutscene.file, def.objects[i], 0, frame);
        const SceneJointPose ape_pose =
            pose_scene_joint(cutscene.file, def.objects[static_cast<std::size_t>(object.link)], 0, frame);
        if (def.objects[i].kind == SceneObjectKind::ball) {
            roll_ball(object, def.objects[i].param != 0 && cutscene.started, pose, ape_pose.pos);
        } else if (def.objects[i].kind == SceneObjectKind::look && (object.flags & 1)) {
            CutsceneObject& owner = cutscene.objects[static_cast<std::size_t>(object.link)];
            if (owner.ape >= 0) {
                Mtx place;
                cutscene_ape_place(cutscene, object.link, frame, place);
                ape_face_dir(cutscene.apes[static_cast<std::size_t>(owner.ape)],
                             cutscene.characters[static_cast<std::size_t>(owner.character)].files, owner.look,
                             owner.look_rest, ape_pose.turn, {place.m[0][3], place.m[1][3], place.m[2][3]}, pose.pos);
            }
        }
    }
}

// decomp2: scnplay_draw_obj SCNOBJ_APE: at the joint, the four a little lower, sized by its x
static Mtx ape_place(const ApeCharacter& files, const SceneJointPose& pose) {
    Vec3 pos = pose.pos;
    if (files.chara <= 3) {
        pos.y += -0.012f * pose.size.y;
    }
    Mtx place = multiply(translation(pos), pose.turn);
    scale(place, {pose.size.x, pose.size.x, pose.size.x});
    return place;
}

bool cutscene_ape_place(const Cutscene& cutscene, int object, float frame, Mtx& place, float* size) {
    const CutsceneObject& owner = cutscene.objects[static_cast<std::size_t>(object)];
    if (owner.ape < 0) {
        return false;
    }
    const SceneJointPose pose = pose_scene_joint(cutscene.file, cutscene_scene(cutscene).objects[static_cast<std::size_t>(object)], 0, frame);
    place = ape_place(cutscene.characters[static_cast<std::size_t>(owner.character)].files, pose);
    if (size) {
        *size = pose.size.x;
    }
    return true;
}

// an ape where a joint puts it; gives where its neck is
static Vec3 draw_one(const Cutscene& cutscene, const CutsceneObject& owner, const SceneJointPose& pose, float part,
                     Scene& scene) {
    if (owner.ape < 0) {
        return pose.pos;
    }
    const Ape& ape = cutscene.apes[static_cast<std::size_t>(owner.ape)];
    const ApeCharacter& files = cutscene.characters[static_cast<std::size_t>(owner.character)].files;
    const Mtx place = ape_place(files, pose);
    draw_ape(ape, files, place, part, scene);
    // decomp2: dialog_speaker_screen_pos: the head bone, moved by the character's dialogHeadOffsets
    static constexpr Vec3 head_offsets[ape_characters] = {
        {0.06f, 0, -0.02f}, {0.15f, 0, -0.05f}, {0.17f, 0, -0.04f}, {0.21f, 0, -0.04f}, {0.27f, 0, 0.02f},
        {0.27f, 0, 0.02f}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0.27f, 0, 0.02f}, {0.27f, 0, 0.02f},
        {0.27f, 0, 0.02f}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
    };
    Mtx head = ape_bone_place(ape, place, 3, part);
    translate(head, head_offsets[files.chara >= 0 && files.chara < ape_characters ? files.chara : 0]);
    return {head.m[0][3], head.m[1][3], head.m[2][3]};
}

// a point on the 640x480 screen; false behind the camera
static bool on_screen(const Scene& scene, Vec3 point, float& x, float& y) {
    const Vec3 seen = transform_point(scene.camera, point);
    if (seen.z >= -0.01f) {
        return false;
    }
    const float half = std::tan(scene.fov_y * 3.14159265f / 360);
    x = 320 + 320 * (seen.x / -seen.z) / (half * 4 / 3);
    y = 240 - 240 * (seen.y / -seen.z) / half;
    return true;
}

// the shell's colour: gone (alpha 0) or white, by the scene of the cutscene's list and its frame.
// decomp2: g_preload_next_stage_files' PRELOAD_BALL_COLOR lines, only in cutscene 5's (stage_select_next.c)
static Colour cutscene_shell(const Cutscene& cutscene) {
    static constexpr Colour white = {1, 1, 1, 1}, gone = {0, 0, 0, 0};
    if (cutscene.playing != 5) {
        return white;
    }
    const int frame = cutscene.frame;
    switch (cutscene.scene - cutscene.first) {
    case 8:
        return gone;
    case 9:
        return frame >= 45 || (frame >= 30 && frame < 33) ? white : gone;
    case 11: // a blink every 5 frames, from 5 to 80
        return frame >= 5 && frame < 80 && (frame / 5) % 2 == 1 ? gone : white;
    default:
        return white;
    }
}

// decomp2: scnplay_draw_obj SCNOBJ_BALL: on its ape, coloured by name, as big as its joint's x
static void draw_scene_ball(const Cutscene& cutscene, const SceneObject& object, const CutsceneObject& made, float frame,
                            const Ball2Models& balls, Scene& scene) {
    // decomp2: colorNames, in ball_colors' order
    static constexpr const char* names[] = {"RED", "BLUE", "YELLOW", "GREEN", "CYAN", "MAGENTA", "BLACK", "WHITE"};
    if (balls.first < 0) {
        return;
    }
    int colour = 0;
    for (int i = 0; i < 8; ++i) {
        if (object.name == names[i]) {
            colour = i;
        }
    }
    const SceneJointPose pose = pose_scene_joint(cutscene.file, object, 0, frame);
    const SceneJointPose ape_pose =
        pose_scene_joint(cutscene.file, cutscene_scene(cutscene).objects[static_cast<std::size_t>(made.link)], 0, frame);
    BallLook look;
    look.place = object.param != 0 ? multiply(translation(ape_pose.pos), to_mtx(made.roll))
                                   : multiply(translation(ape_pose.pos), pose.turn);
    look.size = pose.size.x;
    look.colour = colour;
    draw_ball2(balls, look, ball2_play, scene, cutscene_shell(cutscene));
}

// decomp2: scnplay_draw_obj SCNOBJ_PARTS: the ape's part model of that name (common 90 if it has
// none) at the joint
static void draw_part(const Cutscene& cutscene, const SceneObject& object, const CutsceneObject& made, float frame,
                      Scene& scene) {
    const CutsceneObject& owner = cutscene.objects[static_cast<std::size_t>(made.link)];
    if (owner.character < 0) {
        return;
    }
    const ApeCharacter& files = cutscene.characters[static_cast<std::size_t>(owner.character)].files;
    ModelId model = -1;
    for (std::size_t i = 0; i < files.model_names.size() && files.first >= 0; ++i) {
        if (files.model_names[i] == object.name) {
            model = files.first + static_cast<int>(i);
        }
    }
    if (model < 0) {
        if (cutscene.common_first < 0) {
            return;
        }
        model = cutscene.common_first + 90;
    }
    const SceneJointPose pose = pose_scene_joint(cutscene.file, object, 0, frame);
    Mtx place = multiply(translation(pose.pos), pose.turn);
    scale(place, pose.size);
    ModelDraw draw;
    draw.model = model;
    draw.transform = place;
    scene.models.push_back(draw);
}

void draw_cutscene_apes(Cutscene& cutscene, float frame, float part, const Ball2Models& balls, Scene& scene) {
    const SceneDef& def = cutscene_scene(cutscene);
    for (CutsceneLine& line : cutscene.lines) {
        line.head_seen = false;
    }
    for (std::size_t i = 0; i < def.objects.size(); ++i) {
        const SceneObject& object = def.objects[i];
        const CutsceneObject& made = cutscene.objects[i];
        if (!(made.flags & 1)) {
            continue;
        }
        if (object.kind == SceneObjectKind::ape) {
            const Vec3 neck = draw_one(cutscene, made, pose_scene_joint(cutscene.file, object, 0, frame), part, scene);
            for (CutsceneLine& line : cutscene.lines) {
                if (line.speaker == static_cast<int>(i)) {
                    line.head_seen = on_screen(scene, neck, line.head_x, line.head_y);
                }
            }
        } else if (object.kind == SceneObjectKind::ball && made.link >= 0) {
            draw_scene_ball(cutscene, object, made, frame, balls, scene);
        } else if (object.kind == SceneObjectKind::part && made.link >= 0) {
            draw_part(cutscene, object, made, frame, scene);
        } else if (object.kind == SceneObjectKind::instance && object.name == "SARU" && made.link >= 0) {
            draw_one(cutscene, cutscene.objects[static_cast<std::size_t>(made.link)],
                     pose_scene_joint(cutscene.file, object, 0, frame), part, scene);
        }
    }
}

void free_cutscene_apes(Cutscene& cutscene, Renderer& renderer) {
    for (CutsceneCharacter& character : cutscene.characters) {
        if (character.files.first >= 0) {
            renderer_free_models(renderer, character.files.first);
        }
    }
    cutscene.characters.clear();
    cutscene.apes.clear();
}
