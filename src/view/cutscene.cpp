#include "view/cutscene.hpp"
#include "view/effects.hpp"

#include "disc/big_endian.hpp"
#include "disc/disc.hpp"
#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "stage/game_data.hpp"
#include "stage/thing_spheres.hpp"
#include "view/load_stage2.hpp"
#include "world/course2.hpp"
#include "world/step.hpp"

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

// by chapter. decomp2: scnplay.c sceneFileNames
static constexpr const char* scene_files[] = {
    "SCENE1A", "SCENE1B", "SCENE2", "SCENE3",   "SCENE4",  "SCENE5",  "SCENE6",  "SCENE7",
    "SCENE8",  "SCENE9",  "SCENE10", "SCENELAST", "ENDING1", "ENDING2", "ENDING3", "ENDING4",
};
// and its lines. decomp2: dialog.c dialogFileNames
static constexpr const char* dialog_files[] = {
    "scn1a", "scn1b", "scn2", "scn3", "scn4", "scn5", "scn6", "scn7",
    "scn8", "scn9", "scn10", "scnlast", "scnend1", "scnend2", "scnend3", "scnend4",
};
// a cutscene: a chapter's scenes, first to last (numbered from 1). decomp2: author.c authorCutscenes
struct AuthorCutscene {
    int chapter, first, last;
};
static constexpr AuthorCutscene author_table[] = {
    {0, 1, 18},  {1, 1, 19},  {2, 1, 24},  {3, 1, 29},  {4, 1, 27},  {5, 1, 21},  {6, 1, 12},  {7, 1, 26},
    {8, 1, 12},  {9, 1, 10},  {10, 1, 21}, {11, 1, 8},  {0, 1, 9},   {0, 10, 14}, {0, 15, 18}, {12, 1, 1},
    {12, 2, 2},  {12, 3, 3},  {12, 4, 4},  {13, 1, 1},  {13, 2, 2},  {13, 3, 3},  {13, 4, 4},  {14, 1, 1},
    {14, 2, 2},  {14, 3, 3},  {14, 4, 4},  {15, 1, 10}, {15, 11, 20}, {15, 21, 30}, {15, 31, 40},
};
static_assert(std::size(author_table) == author_cutscenes);
static_assert(std::size(scene_files) == std::size(dialog_files));
// each chapter's music cues in mkb2.main_loop.rel's .data, one after another: bgm1A .. bgmLast at
// lbl_1_data_716C8 .. lbl_1_data_71CF4 and bgmEnd1 .. bgmEnd4 at lbl_1_data_71D1C .. 0x71E0C (the decomp's
// symbols.txt), 0x14 bytes each
static constexpr std::uint32_t music_tables = 0x716C8;
static constexpr int music_counts[] = {5, 5, 14, 10, 9, 7, 5, 9, 4, 4, 7, 2, 4, 4, 4, 4};
static_assert(std::size(music_counts) == std::size(scene_files));

// decomp2: scene_sound.c bgmTables
static void read_music(Cutscene& cutscene, const Disc& disc, int chapter) {
    std::uint32_t at = music_tables;
    for (int i = 0; i < chapter; ++i) {
        at += static_cast<std::uint32_t>(music_counts[i]) * 0x14;
    }
    std::vector<std::uint8_t> table(static_cast<std::size_t>(music_counts[chapter]) * 0x14);
    std::string error;
    if (!disc_read_rel(disc, "mkb2.main_loop.rel", 5, at, table.data(), table.size(), error)) {
        SDL_Log("cutscene: music: %s", error.c_str());
        return;
    }
    for (std::size_t i = 0; i + 0x14 <= table.size(); i += 0x14) {
        cutscene.music.push_back({static_cast<std::int32_t>(be32(table, i)), static_cast<std::int32_t>(be32(table, i + 8)),
                                  static_cast<std::int32_t>(be32(table, i + 0xC)), static_cast<std::int8_t>(table[i + 0x10])});
    }
}

// a fade at either end of it, in steps. decomp2: author_story_init, author_story_tick
static constexpr int fade_steps = 30;
static constexpr int ending_skip_steps = 60;

const SceneDef& cutscene_scene(const Cutscene& cutscene) {
    return cutscene.file.scenes[static_cast<std::size_t>(cutscene.scene)];
}

static int find_stage_index(const Cutscene& cutscene, int id) {
    for (std::size_t i = 0; i < cutscene.stages.size(); ++i) {
        if (cutscene.stages[i].id == id) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// a scene's stage, read once a cutscene. decomp2: scnplay_load_stage
static void read_stage(Cutscene& cutscene, const Disc& disc, Renderer& renderer, int id) {
    if (id <= 0 || find_stage_index(cutscene, id) >= 0) {
        return;
    }
    CutsceneStage& stage = cutscene.stages.emplace_back();
    stage.id = id;
    char path[64];
    std::snprintf(path, sizeof path, "stage/STAGE%03d.lz", id);
    std::vector<std::uint8_t> bytes;
    std::string error;
    auto layout = std::make_unique<Stage>();
    layout->game = Game::two;
    layout->id = static_cast<std::uint16_t>(id);
    if (!disc_read_lz(disc, path, bytes, error) || !parse_stage2(bytes, *layout, error)) {
        SDL_Log("cutscene: %s: %s", path, error.c_str());
        return;
    }
    find_thing_spheres(disc, *layout);
    load_stage2_view(stage.view, disc, *layout, renderer);
    stage.clock = std::make_unique<World>();
    stage.layout = std::move(layout);
}

// the stage and its background from their first step. decomp2: scnplay_load_stage (load_stage ends the
// stage and background events and it starts them again, so every scene; event_stage_init clears the clock)
static void restart_stage(CutsceneStage& stage, const Renderer& renderer) {
    World& clock = *stage.clock;
    clock.tick = 0;
    clock.phase = StagePhase::play;
    reset_groups(clock, *stage.layout);
    reset_group_clocks(clock, *stage.layout, 0);
    start_stage2_theme(stage.view, *stage.layout, renderer);
}

// init/common's models, the last place a scene's model is looked for
static void read_common(Cutscene& cutscene, const Disc& disc, Renderer& renderer) {
    std::vector<std::uint8_t> gma, tpl;
    std::string error;
    ModelSet set;
    if (!disc_read(disc, "init/common.gma", gma, error) || !disc_read(disc, "init/common.tpl", tpl, error) ||
        !load_gma(gma, tpl, set, error, 2)) {
        SDL_Log("cutscene: init/common: %s", error.c_str());
        return;
    }
    cutscene.common_first = renderer_upload_models(renderer, set);
    for (std::size_t i = 0; cutscene.common_first >= 0 && i < set.models.size(); ++i) {
        const Model& model = set.models[i];
        cutscene.common.emplace(model.name, PlaceModel{cutscene.common_first + static_cast<int>(i), model.centre,
                                                       model.radius, false});
    }
    // decomp2: load_efcmdl: the scenes' effect models
    ModelSet effects;
    if (!disc_read(disc, "init/efcmdl.gma", gma, error) || !disc_read(disc, "init/efcmdl.tpl", tpl, error) ||
        !load_gma(gma, tpl, effects, error, 2)) {
        SDL_Log("cutscene: init/efcmdl: %s", error.c_str());
        return;
    }
    cutscene.effect_first = renderer_upload_models(renderer, effects);
    for (std::size_t i = 0; cutscene.effect_first >= 0 && i < effects.models.size(); ++i) {
        const Model& model = effects.models[i];
        cutscene.effect_models.push_back({cutscene.effect_first + static_cast<int>(i), model.centre, model.radius, false});
    }
}

// decomp2: load_scene_files (scenes and lines; the sounds are scene_sound.c's), and every stage it
// stands on, so a cut never waits on the disc
static void open_chapter(Cutscene& cutscene, const Disc& disc, Renderer& renderer, int chapter) {
    cutscene.chapter = chapter;
    if (chapter < 0 || chapter >= static_cast<int>(std::size(scene_files))) {
        return;
    }
    std::vector<std::uint8_t> bytes;
    std::string error;
    const std::string path = std::string("scnplay/scndat_") + scene_files[chapter] + ".bin";
    if (!disc_read(disc, path, bytes, error) || !parse_scene_file(bytes, cutscene.file, error)) {
        SDL_Log("cutscene: %s: %s", path.c_str(), error.c_str());
        cutscene.file = {};
        return;
    }
    if (!disc_read(disc, std::string("dlg/") + dialog_files[chapter] + "_e.bin", cutscene.dialog, error)) {
        SDL_Log("cutscene: %s", error.c_str());
        cutscene.dialog.clear();
    }
    read_music(cutscene, disc, chapter);
    for (const SceneDef& scene : cutscene.file.scenes) {
        read_stage(cutscene, disc, renderer, scene.stage);
    }
    if (cutscene.common_first < 0) {
        read_common(cutscene, disc, renderer);
    }
}

// the ape object an object goes with: the first with its link number
static int linked_ape(const SceneDef& def, int link) {
    for (std::size_t i = 0; i < def.objects.size(); ++i) {
        if (def.objects[i].kind == SceneObjectKind::ape && def.objects[i].link == link) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// decomp2: scnplay_start, scnplay_init_obj (the links), scnplay_reset (the camera)
static void start_scene(Cutscene& cutscene, const Disc& disc, Renderer& renderer) {
    const SceneDef& def = cutscene_scene(cutscene);
    cutscene.frame = 0;
    cutscene.started = false;
    cutscene.eye = {10, 10, 10};
    cutscene.look_at = {0, 0, 0};
    cutscene.lines.clear();
    // decomp2: fn_1_144020, fn_1_143CC0, fn_1_152D70: the last scene's effects go
    cutscene.effects.clear();
    cutscene.sparks.clear();
    cutscene.particles.clear();
    cutscene.objects.assign(def.objects.size(), {});
    for (std::size_t i = 0; i < def.objects.size(); ++i) {
        const SceneObject& object = def.objects[i];
        CutsceneObject& made = cutscene.objects[i];
        switch (object.kind) {
        case SceneObjectKind::motion:
        case SceneObjectKind::ball:
        case SceneObjectKind::look:
        case SceneObjectKind::part:
        case SceneObjectKind::textures:
            made.link = linked_ape(def, object.link);
            break;
        case SceneObjectKind::dialog:
        case SceneObjectKind::soft_effect:
            made.link = object.name.starts_with("SARU") ? linked_ape(def, object.link) : -1;
            break;
        case SceneObjectKind::instance:
            if (object.name == "SARU") {
                made.link = linked_ape(def, object.link);
            } else {
                for (std::size_t j = 0; j < def.objects.size(); ++j) {
                    if (def.objects[j].kind == SceneObjectKind::model && def.objects[j].name == object.name) {
                        made.link = static_cast<int>(j);
                    }
                }
            }
            break;
        default:
            break;
        }
    }
    const int stage = find_stage_index(cutscene, def.stage);
    cutscene.shown_stage = stage >= 0 && cutscene.stages[static_cast<std::size_t>(stage)].layout ? stage : -1;
    if (cutscene.shown_stage >= 0) {
        restart_stage(cutscene.stages[static_cast<std::size_t>(stage)], renderer);
    }
    start_cutscene_apes(cutscene, disc, renderer);
}

// one step. decomp2: smd_author_play_tick, scnplay_tick, scnplay_tick_obj (the on and off flags),
// author_story_tick (the fade out)
static void place_camera(Cutscene& cutscene, float at, Scene& scene);

// the world's own parts (lava's embers, the sea's snow, the pot's steam) go on in a scene too, with
// the scene's camera as their eyes. decomp2: the worlds' bg_*_tick
// what the bath's spa takes from a story scene: its rings and ape 0's joints. decomp2:
// bg_bubble_init's courseFlags 0x04000000, bubble_spa_tick's get_ape_by_idx(0), fn_1_15F7E4
static void tell_spa(const Cutscene& cutscene, const Renderer& renderer, SpaScene& spa) {
    static constexpr int joints[spa_joints] = {9, 5, 1, 24, 19};
    static constexpr int first_ring = 17, ripple_model = 20;
    spa.story = true;
    const int id = cutscene.scene + 1;
    spa.ripples_shown = (cutscene.chapter == 6 && id == 8) || (cutscene.chapter == 7 && (id == 4 || id == 14));
    for (int i = 0; i < 3; ++i) {
        const std::size_t at = static_cast<std::size_t>(first_ring + i);
        spa.rings[static_cast<std::size_t>(i)] = at < cutscene.effect_models.size() ? cutscene.effect_models[at] : PlaceModel{};
    }
    if (spa.ripple_picture == no_texture && static_cast<std::size_t>(ripple_model) < cutscene.effect_models.size()) {
        spa.ripple_picture = renderer_model_texture(renderer, cutscene.effect_models[ripple_model].id);
    }
    spa.has_ape = false;
    for (std::size_t i = 0; i < cutscene.objects.size(); ++i) {
        const int ape = cutscene.objects[i].ape;
        if (ape < 0) {
            continue;
        }
        Mtx place = identity();
        if (static_cast<std::size_t>(ape) < cutscene.apes.size() &&
            cutscene_ape_place(cutscene, static_cast<int>(i), static_cast<float>(cutscene.frame), place)) {
            for (int j = 0; j < spa_joints; ++j) {
                const Mtx bone = ape_bone_place(cutscene.apes[static_cast<std::size_t>(ape)], place, joints[j], 1);
                spa.joints[static_cast<std::size_t>(j)] = {bone.m[0][3], bone.m[1][3], bone.m[2][3]};
            }
            spa.has_ape = true;
        }
        return;
    }
}

static void step_theme(Cutscene& cutscene, const Renderer& renderer) {
    if (cutscene.shown_stage < 0) {
        return;
    }
    Scene seen;
    place_camera(cutscene, static_cast<float>(cutscene.frame), seen);
    cutscene.step_from = cutscene.frame <= 1 ? seen.camera : cutscene.step_to; // a cut: no streaks
    cutscene.step_to = seen.camera;
    CutsceneStage& stage = cutscene.stages[static_cast<std::size_t>(cutscene.shown_stage)];
    Stage2Eyes eyes;
    eyes.seen[max_players] = true;
    eyes.cameras[max_players] = seen.camera;
    if (bubble_world(stage.view.theme)) {
        tell_spa(cutscene, renderer, stage.view.bubble.spa_scene);
    }
    step_stage2_theme(stage.view, *stage.layout, *stage.clock, eyes, true);
}

static void step_cutscene(Cutscene& cutscene, const Disc& disc, Renderer& renderer) {
    if (cutscene.started && cutscene.frame >= cutscene_scene(cutscene).length) {
        if (cutscene.scene >= cutscene.last) {
            cutscene.ended = true;
            cutscene.done = true;
            return;
        }
        cutscene.scene += 1;
        start_scene(cutscene, disc, renderer);
    }
    if (cutscene.started) {
        cutscene.frame += 1;
    }
    const SceneDef& def = cutscene_scene(cutscene);
    for (std::size_t i = 0; i < def.objects.size(); ++i) {
        CutsceneObject& object = cutscene.objects[i];
        object.flags &= ~6u;
        if (scene_object_on(cutscene.file, def.objects[i], cutscene.frame)) {
            if (!(object.flags & 1)) {
                object.flags |= 0xB;
            }
        } else if (object.flags & 1) {
            object.flags = (object.flags & ~1u) | 4;
        }
    }
    step_cutscene_apes(cutscene);
    step_cutscene_lines(cutscene);
    step_cutscene_fx(cutscene, &renderer_probes(renderer));
    // decomp2: scene_bgm_tick (a held start is played where it goes on)
    for (const CutsceneMusic& cue : cutscene.music) {
        if (cue.scene == cutscene.scene + 1 && cue.frame == cutscene.frame && cue.type != 2) {
            cutscene.songs.push_back(cue.type == 1 ? -1 : cue.track);
            cutscene.song_started = true;
        }
    }
    if (cutscene.shown_stage >= 0) {
        cutscene.stages[static_cast<std::size_t>(cutscene.shown_stage)].clock->tick += 1;
    }
    step_theme(cutscene, renderer);
    cutscene.started = true;

    // the last 30 steps of the last scene fade out by themselves
    const bool last = cutscene.scene == cutscene.last;
    const int left = def.length - cutscene.frame;
    if (!cutscene.fading && last && left <= fade_steps) {
        cutscene.fading = true;
        cutscene.fade_total = cutscene.fade_left = std::max(left, 1);
    } else if (cutscene.fading) {
        cutscene.fade_left -= 1;
        if (cutscene.fade_left <= 0) {
            cutscene.done = true;
        }
    }
    cutscene.age += 1;
}

void skip_cutscene(Cutscene& cutscene) {
    if (cutscene.playing < 0 || cutscene.fading) {
        return;
    }
    cutscene.fading = true;
    // decomp2: author_ending_tick: an ending's Start fades to white over 60
    cutscene.fade_total = cutscene.fade_left = cutscene.white ? ending_skip_steps : fade_steps;
}

float cutscene_fade(const Cutscene& cutscene) {
    if (cutscene.playing < 0) {
        return 0;
    }
    if (cutscene.done) {
        return 1;
    }
    const float step = cutscene.pending;
    float out = 0;
    if (cutscene.fading && cutscene.fade_total > 0) {
        out = std::clamp(1 - (static_cast<float>(cutscene.fade_left) - step) / static_cast<float>(cutscene.fade_total),
                         0.0f, 1.0f);
    }
    // in from black over its first 30
    const float in = std::clamp(1 - (static_cast<float>(cutscene.age) + step) / fade_steps, 0.0f, 1.0f);
    return std::max(out, in);
}

void forget_cutscene(Cutscene& cutscene, Renderer& renderer) {
    free_cutscene_apes(cutscene, renderer);
    for (CutsceneStage& stage : cutscene.stages) {
        free_stage2_view(stage.view, renderer);
    }
    if (cutscene.common_first >= 0) {
        renderer_free_models(renderer, cutscene.common_first);
    }
    if (cutscene.effect_first >= 0) {
        renderer_free_models(renderer, cutscene.effect_first);
    }
    cutscene = {};
}

// a model of the scene: the stage's, then its background's, then common's. decomp2: scnplay_draw_obj
PlaceModel find_scene_model(const Cutscene& cutscene, const std::string& name) {
    if (cutscene.shown_stage >= 0) {
        const PlaceModel found = find_model(cutscene.stages[static_cast<std::size_t>(cutscene.shown_stage)].view.base, name);
        if (found.id >= 0) {
            return found;
        }
    }
    const auto it = cutscene.common.find(name);
    return it != cutscene.common.end() ? it->second : PlaceModel{};
}

// where a joint puts what it moves: moved, turned, sized
static Mtx joint_place(const SceneJointPose& pose) {
    Mtx m = translation(pose.pos);
    m = multiply(m, pose.turn);
    scale(m, pose.size);
    return m;
}

Mtx cutscene_joint_place(const Cutscene& cutscene, int object, float frame) {
    return joint_place(pose_scene_joint(cutscene.file, cutscene_scene(cutscene).objects[static_cast<std::size_t>(object)], 0, frame));
}

static float wrapped(float value) {
    return static_cast<float>(static_cast<std::uint8_t>(static_cast<int>(value * 255))) / 255;
}

// The scene's lights join the stage's: light_init puts them in the pool (LIGHT_ID_TEST), and
// init_light_groups adds those to the default group (the stage's sun) and to the background's.
// Gives which of Scene::lights they are; `ambient` is the ambient object's, for the objects and apes
// drawn after it (the stage and background keep their group's). decomp2: scnplay_tick_obj's lights,
// scnplay_draw_obj SCNOBJ_AMBIENT, light.c init_light_groups, load_light (GX_DA_STEEP, GX_SP_OFF)
static std::uint32_t add_lights(const Cutscene& cutscene, float at, Scene& scene, bool& has_ambient,
                                Colour& ambient) {
    const SceneDef& def = cutscene_scene(cutscene);
    std::uint32_t mask = 0;
    has_ambient = false;
    for (std::size_t i = 0; i < def.objects.size(); ++i) {
        const SceneObject& object = def.objects[i];
        const bool lamp = object.kind == SceneObjectKind::light || object.kind == SceneObjectKind::point_light ||
                          object.kind == SceneObjectKind::spot_light;
        if (object.kind == SceneObjectKind::ambient && (cutscene.objects[i].flags & 1)) {
            const SceneJointPose pose = pose_scene_joint(cutscene.file, object, 0, at);
            has_ambient = true;
            ambient = {pose.size.x, pose.size.y, pose.size.z, 1};
        }
        // a group holds 8: the stage's sun and 7 of the scene's
        if (!lamp || scene.lights.size() >= static_cast<std::size_t>(std::min(max_lights, 8))) {
            continue;
        }
        const SceneJointPose pose = pose_scene_joint(cutscene.file, object, 0, at);
        // a light's colour goes to GX as bytes: past 1 it wraps round. decomp2: light.c (lightColor.r = red * 255)
        const Colour bytes = {wrapped(pose.size.x), wrapped(pose.size.y), wrapped(pose.size.z), 1};
        mask |= 1u << scene.lights.size();
        Light& light = scene.lights.emplace_back();
        light.colour = bytes;
        if (object.kind == SceneObjectKind::light) {
            light.direction = length(pose.pos) > 0 ? pose.pos * (-1 / length(pose.pos)) : Vec3{0, -1, 0};
            continue;
        }
        // a point and a spot alike: the pool light's spotFn stays GX_SP_OFF (0), so the spot has no cone
        const bool spot = object.kind == SceneObjectKind::spot_light;
        const SceneJointPose target = pose_scene_joint(cutscene.file, object, 1, at);
        light.point = true;
        light.direction = pose.pos;
        const float reach = std::max(target.size.y, 0.01f);
        const float bright = spot ? 0.05f : 0.55f; // decomp2: k1 + 0.05
        light.falloff[2] = (1 - bright) / (bright * reach * reach);
    }
    return mask;
}

// the camera. decomp2: scnplay_tick_obj SCNOBJ_CAM_*, camera_func_85
static void place_camera(Cutscene& cutscene, float at, Scene& scene) {
    const SceneDef& def = cutscene_scene(cutscene);
    float fov = 0x2AAA, roll = 0;
    for (const SceneObject& object : def.objects) {
        const SceneJointPose pose = pose_scene_joint(cutscene.file, object, 0, at);
        if (object.kind == SceneObjectKind::eye) {
            cutscene.eye = pose.pos;
        } else if (object.kind == SceneObjectKind::look_at) {
            cutscene.look_at = pose.pos;
        } else if (object.kind == SceneObjectKind::lens) {
            constexpr float to_angle_units = 10430.378f;
            fov = static_cast<float>(static_cast<std::int16_t>(to_angle_units * pose.rot.x));
            roll = static_cast<float>(static_cast<std::int16_t>(to_angle_units * pose.rot.z));
        }
    }
    PlayCamera camera{};
    camera.eye = cutscene.eye;
    face(camera, cutscene.look_at - cutscene.eye);
    Mtx m = identity();
    rotate_z(m, -static_cast<int>(roll));
    rotate_x(m, -camera.rot.x);
    rotate_y(m, -camera.rot.y);
    translate(m, -camera.eye);
    scene.camera = m;
    scene.fov_y = fov * 360 / 65536;
    cutscene.tan_half = std::tan(scene.fov_y * 3.14159265f / 360);
}

void draw_cutscene(Cutscene& cutscene, GameData& data, Renderer& renderer, const Ball2Models& balls, int wanted,
                   float seconds, FreeCamera& free, Frame& frame) {
    cutscene.aspect = static_cast<float>(renderer.width) / static_cast<float>(std::max(renderer.height, 1));
    if (wanted != cutscene.playing) {
        const int start_at = cutscene.start_at;
        forget_cutscene(cutscene, renderer);
        cutscene.start_at = start_at;
        if (wanted < 0) {
            return;
        }
        const AuthorCutscene& listed = author_table[std::clamp(wanted, 0, author_cutscenes - 1)];
        open_chapter(cutscene, data.discs[1], renderer, listed.chapter);
        cutscene.playing = wanted;
        cutscene.white = is_ending_cutscene(wanted);
        cutscene.first = listed.first - 1;
        cutscene.last = std::min(listed.last, static_cast<int>(cutscene.file.scenes.size())) - 1;
        if (cutscene.last < cutscene.first) {
            cutscene.done = true; // nothing to show: go on
            return;
        }
        cutscene.scene = std::clamp(cutscene.first + cutscene.start_at, cutscene.first, cutscene.last);
        start_scene(cutscene, data.discs[1], renderer);
        step_cutscene(cutscene, data.discs[1], renderer);
        seconds = 0; // the reading took its time
    }
    if (cutscene.file.scenes.empty()) {
        return;
    }
    for (cutscene.pending = std::min(cutscene.pending + seconds * 60, 4.0f);
         cutscene.pending >= 1 && !cutscene.done; cutscene.pending -= 1) {
        step_cutscene(cutscene, data.discs[1], renderer);
    }
    cutscene.pending = std::min(cutscene.pending, 0.999f);
    const float part = cutscene.pending;
    // between the last step's frame and this one's
    const float at = cutscene.frame > 0 && !cutscene.ended ? static_cast<float>(cutscene.frame - 1) + part
                                                           : static_cast<float>(cutscene.frame);
    cutscene.shown_at = at;

    Scene scene;
    place_camera(cutscene, at, scene);
    free_camera_take(free, scene); // or this machine's own eye
    std::uint32_t lit_by = 0; // the default group's
    if (cutscene.shown_stage >= 0) {
        const CutsceneStage& stage = cutscene.stages[static_cast<std::size_t>(cutscene.shown_stage)];
        draw_stage2(stage.view, *stage.layout, *stage.clock, *stage.clock, identity(), part, scene);
        lit_by = 1; // the stage's sun
    }
    const Colour background_ambient = scene.ambient;
    bool has_ambient = false;
    Colour ambient;
    const std::uint32_t scene_lights = add_lights(cutscene, at, scene, has_ambient, ambient);
    lit_by |= scene_lights;
    for (ModelDraw& draw : scene.models) {
        draw.light_mask |= scene_lights;
    }
    const std::size_t stage_models = scene.models.size();
    const SceneDef& def = cutscene_scene(cutscene);
    for (std::size_t i = 0; i < def.objects.size(); ++i) {
        const SceneObject& object = def.objects[i];
        const bool model = object.kind == SceneObjectKind::model ||
                           (object.kind == SceneObjectKind::instance && object.name != "SARU");
        if (!model || !(cutscene.objects[i].flags & 1)) {
            continue;
        }
        const PlaceModel found = find_scene_model(cutscene, object.name);
        if (found.id < 0) {
            continue;
        }
        ModelDraw draw;
        draw.model = found.id;
        draw.transform = joint_place(pose_scene_joint(cutscene.file, object, 0, at));
        scene.models.push_back(draw);
    }
    draw_cutscene_apes(cutscene, at, part, balls, scene);
    const Vec3 sun = scene.lights.empty() ? Vec3{0, -1, 0} : scene.lights[0].direction;
    draw_cutscene_fx(cutscene, renderer, at, part, background_ambient, sun, scene);
    if (cutscene.shown_stage >= 0) {
        const EffectViewer eyes = {max_players, true, cutscene.step_from, cutscene.step_to,
                                   static_cast<float>(renderer.width) / static_cast<float>(std::max(renderer.height, 1))};
        draw_stage2_air(cutscene.stages[static_cast<std::size_t>(cutscene.shown_stage)].view, eyes, identity(), part,
                        scene);
    }
    for (std::size_t m = stage_models; m < scene.models.size(); ++m) {
        scene.models[m].light_mask = lit_by;
        scene.models[m].own_ambient = has_ambient;
        scene.models[m].ambient = ambient;
    }
    // the whole picture is the scene's
    frame.scenes.clear();
    frame.reflections.clear();
    frame.scenes.push_back(std::move(scene));
}

std::vector<Colour> cutscene_fade_colours(const Cutscene& cutscene) {
    std::vector<Colour> out;
    if (cutscene.playing < 0 || cutscene.file.scenes.empty()) {
        return out;
    }
    const SceneDef& def = cutscene_scene(cutscene);
    for (std::size_t i = 0; i < def.objects.size(); ++i) {
        if (def.objects[i].kind != SceneObjectKind::fade || !(cutscene.objects[i].flags & 1)) {
            continue;
        }
        // decomp2: scnplay_draw_obj SCNOBJ_FADE: its colour from its size, how much from its height
        const SceneJointPose pose = pose_scene_joint(cutscene.file, def.objects[i], 0, cutscene.shown_at);
        out.push_back({std::clamp(pose.size.x, 0.0f, 1.0f), std::clamp(pose.size.y, 0.0f, 1.0f),
                       std::clamp(pose.size.z, 0.0f, 1.0f), std::clamp(pose.pos.y, 0.0f, 1.0f)});
    }
    return out;
}
