// Monkey Soccer's ball and men, from the game's own models. decomp2: mini_futsal.c (futsal_draw,
// futsal_draw_player_ball, futsal_load_apes, futsal_ape_thread, futsal_ape_motion)
#include "view/soccer_view.hpp"

#include "formats/model.hpp"
#include "formats/motion.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/draw.hpp"

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <cmath>

static constexpr int ball_model = 0;   // BALL
static constexpr int shadow_model = 3; // under a man
static constexpr int gloss_model = 32; // over a man's ball
static constexpr int man_ball_models[4] = {22, 23, 28, 29}; // near, then far
// each team's ball by its character, the second team's after; then the keepers'.
// decomp2: futsal_init's models[8], and 25 and 27
static constexpr int kit_models[soccer_kits] = {24, 26, 34, 35, 1, 2, 9, 13, 25, 27};
static constexpr int futsal_scene = 0x15;   // its own motion set (scene_names)
static constexpr std::uint32_t ape_standing = 1;

// The play's motion states (futsal.mal), by FutsalPlayer.action; 6 and 7 are the common MAL's goal
// and lose. decomp2: futsalActionMotions
static constexpr int action_motions[8] = {2, 0, 1, 2, 3, 4, 7, 8};

// the bones a mirrored motion swaps. decomp2: mirrorTable (mini_futsal.c)
static constexpr std::uint32_t mirror_table[] = {
    0x31000000, 0x00000000, 0x3800B400, 0x00010000, 0x01000000, 0x00020000, 0x10004C00, 0x00030000,
    0x01000000, 0x00040000, 0x18000000, 0x00090000, 0x40000000, 0x00000000, 0x01000000, 0x000B0000,
    0x18000000, 0x000C0000, 0x18000000, 0x00050000, 0x40000000, 0x00000000, 0x01000000, 0x00070000,
    0x18000000, 0x00080000, 0x3800B400, 0x000D0000, 0x40000000, 0x00000000, 0x18000000, 0x00140000,
    0x40000000, 0x00000000, 0x01000000, 0x00160000, 0x18000000, 0x00170000, 0x18000000, 0x00180000,
    0x18000000, 0x000F0000, 0x40000000, 0x00000000, 0x01000000, 0x00110000, 0x18000000, 0x00120000,
    0x18000000, 0x00130000, 0x18000000, 0x00000000, 0x18000000, 0x00010000, 0x18000000, 0x00020000,
    0x18000000, 0x00030000, 0x18000000, 0x00040000, 0x18000000, 0x00050000, 0x18000000, 0x00060000,
    0x18000000, 0x00070000, 0x18000000, 0x00080000, 0x18000000, 0x00090000, 0x18000000, 0x000A0000,
    0x18000000, 0x000B0000, 0x18000000, 0x000C0000, 0x18000000, 0x000D0000, 0x18000000, 0x000E0000,
    0x18000000, 0x000F0000,
};

// what the view reads of a man
struct ManSeen {
    bool active;
    int team;
    bool keeper;
    Vec3 pos, vel;
    float face_sin, face_cos;
    int action, action_sub, action_frame;
    bool mirror, dribble;
    int tackle;
    Quat ball_rot;
    int mot_scene, mot_state, mot_sub;
    float mot_frame; // * 4
};

// a man as drawn: the world's, or the replay's recording for where he is and his motion
static ManSeen see_man(const World& world, const SoccerPoses& poses, int i) {
    const SoccerMan& man = world.soccer.men[i];
    const SoccerManPose& pose = poses.men[i];
    ManSeen out{};
    out.active = man.active != 0;
    out.team = man.team;
    out.keeper = man.index % soccer_side == soccer_keeper;
    out.pos = pose.pos;
    out.vel = pose.vel;
    out.face_sin = pose.face.sin;
    out.face_cos = pose.face.cos;
    out.action = man.action;
    out.action_sub = man.action_sub;
    out.action_frame = man.action_frame;
    out.mirror = pose.mirror != 0;
    out.dribble = man.dribble != 0;
    out.tackle = pose.tackle;
    out.ball_rot = pose.ball_rot;
    out.mot_scene = pose.mot_scene;
    out.mot_state = pose.mot_state;
    out.mot_sub = pose.mot_sub;
    out.mot_frame = pose.mot_frame;
    return out;
}

static int team_chara(const World& world, int team) {
    return world.soccer.match.chara[team];
}

void read_soccer_ahead(const SoccerView& view, SetsAhead& ahead, const Disc& disc2) {
    if (view.loaded) {
        return;
    }
    read_set_ahead(ahead, disc2, "init/m_fut2.gma", "init/m_fut2.tpl", SetFormat::gma2);
    for (int chara = 0; chara < 4; ++chara) {
        read_ape_ahead(ahead, disc2, chara, futsal_scene, true);
    }
}

bool put_up_soccer_ape(SoccerView& view, SetsAhead& ahead, const Disc& disc2, Renderer& renderer) {
    for (int chara = 0; chara < 4; ++chara) {
        if (!view.cast.characters[chara].loaded) {
            take_ape(ahead, view.cast.characters[chara], disc2, renderer, chara, futsal_scene, true);
            return true;
        }
    }
    return false;
}

void load_soccer_view(SoccerView& view, SetsAhead& ahead, const Disc& disc, Renderer& renderer) {
    if (view.loaded) {
        return;
    }
    view.loaded = true;
    ModelSet set;
    std::string error;
    if (!take_set(ahead, disc, "init/m_fut2.gma", "init/m_fut2.tpl", SetFormat::gma2, set, error)) {
        SDL_Log("soccer: %s", error.c_str());
        return;
    }
    // each kit's man's ball: the ball models with the team ball's two pictures.
    // decomp2: futsal_draw_player_ball (GXInitTexObjData)
    const int base = static_cast<int>(set.models.size());
    auto pictures = [&](const Model& model) {
        std::vector<int> out;
        for (const ModelShape& shape : model.shapes) {
            for (int l = 0; l < shape.layer_count; ++l) {
                const int t = shape.layers[l].texture;
                if (t >= 0 && std::find(out.begin(), out.end(), t) == out.end()) {
                    out.push_back(t);
                }
            }
        }
        return out;
    };
    for (int kit : kit_models) {
        const std::vector<int> kit_pictures = pictures(set.models[kit]);
        for (int number : man_ball_models) {
            Model copy = set.models[number];
            const std::vector<int> own = pictures(copy);
            for (ModelShape& shape : copy.shapes) {
                for (int l = 0; l < shape.layer_count; ++l) {
                    const auto at = std::find(own.begin(), own.end(), shape.layers[l].texture);
                    const std::size_t n = static_cast<std::size_t>(at - own.begin());
                    if (at != own.end() && n < 2 && n < kit_pictures.size()) {
                        shape.layers[l].texture = kit_pictures[n];
                    }
                }
            }
            set.models.push_back(copy);
        }
    }
    view.first = renderer_upload_models(renderer, set);
    view.kits = view.first + base;
    // decomp2: futsal_load_apes (load_ape_gameplay(chara, 2, 1): the "s" models)
    for (int chara = 0; chara < 4; ++chara) {
        take_ape(ahead, view.cast.characters[chara], disc, renderer, chara, futsal_scene, true);
    }
    view.ape_chara.fill(-1);
}

// the ape's motion: by the man's action and speed. decomp2: futsal_ape_motion
static void choose_motion(Ape& ape, const ApeCharacter& files, const ManSeen& man, float speed, bool replay,
                          bool frozen) {
    if (replay) {
        ape_ask(ape, files, man.mot_scene, man.mot_state, man.mot_sub);
        ape_ask_frame(ape, 0.25f * man.mot_frame);
        if (frozen) {
            ape_ask_blend(ape, 0);
        }
    } else if (man.action == 6 || man.action == 7) {
        ape_ask(ape, files, 0, action_motions[man.action], man.action_sub);
    } else if (man.action > 0 && man.action < 8) {
        if (man.action == 4 || (man.action == 5 && man.action_sub >= 2 && man.action_sub <= 5)) {
            ape_ask_blend(ape, 0);
        }
        ape_ask(ape, files, futsal_scene, action_motions[man.action], man.action_sub);
        if (man.action_frame != 0xFF) {
            ape_ask_frame(ape, 0.25f * man.action_frame);
        }
    } else if (!(ape_in_state(ape, futsal_scene, 4) &&
                 (ape_in_sub(ape, 3) || ape_in_sub(ape, 4) || ape_in_sub(ape, 5)) && man.tackle > 0) &&
               (!(ape_in_state(ape, futsal_scene, 0) || ape_in_state(ape, futsal_scene, 1) ||
                  ape_in_state(ape, futsal_scene, 2) || ape_in_state(ape, futsal_scene, 3)) ||
                (ape.flags & 0x2000))) {
        if (!ape_in_state(ape, 0, 2)) {
            if (std::uint16_t* flags = ape_sub_flags(ape, files)) {
                *flags &= ~3;
            }
        }
        // how fast: 0 standing to 10
        static constexpr float levels[10] = {0.011f, 0.022f, 0.033f, 0.044f, 0.055f,
                                             0.066f, 0.077f, 0.088f, 0.099f, 0.10999988f};
        int level = 0;
        while (level < 10 && speed > levels[level]) {
            ++level;
        }
        if (level == 0) {
            if (!ape_in_state(ape, 0, 1)) {
                // somewhere in the standing motion; the original rolls a die
                const float frames = ape_motion_frames(ape, files, 0, 1, 0);
                ape_ask_frame(ape, 1.0f + 0.5f * (frames - 1.0f));
            }
            ape.ask_scene = 0;
            ape.ask_state = 1;
            ape.ask_sub = 0;
        } else if (man.dribble) {
            ape.ask_scene = futsal_scene;
            ape.ask_state = 0x69;
            ape.ask_sub = level;
        } else {
            ape.ask_scene = 0;
            ape.ask_state = 2;
            ape.ask_sub = level;
        }
    }
    ape_set_speed(ape, 1.0f); // futsalState.speed
    ape_set_mirror_table(ape, mirror_table);
    ape_set_mirrored(ape, man.mirror);
}

// decomp2: futsal_ape_thread, futsal_ape_turn, futsal_load_apes
void step_soccer_view(SoccerView& view, const World& world, const SoccerPoses& poses) {
    if (view.first < 0) {
        return;
    }
    // each team: its character and four others, in the character's own order
    static constexpr int line_ups[4][soccer_side] = {
        {2, 1, 0, 3, 1}, {2, 2, 1, 0, 3}, {0, 1, 3, 3, 2}, {3, 1, 0, 2, 0}};
    for (int i = 0; i < soccer_men; ++i) {
        const ManSeen man = see_man(world, poses, i);
        const int team = man.team & 1;
        const int chara = line_ups[team_chara(world, team) & 3][i % soccer_side];
        const ApeCharacter& files = view.cast.characters[chara];
        Ape& ape = view.apes[i];
        const bool fresh = view.ape_chara[i] != chara;
        if (fresh) {
            start_ape(ape, files, team);
            view.ape_chara[i] = chara;
        }
        if (!man.active) {
            continue;
        }
        ape.last_facing = ape.facing;
        ape.flags &= ~0x13u;
        if (sum_of_squares(man.vel) < 0.000001f) {
            ape.flags |= ape_standing;
        }
        // where he faces
        Mtx turn = identity();
        rotate_y(turn, arc_tangent(man.face_sin, man.face_cos));
        rotate_y(turn, -0x4000);
        ape.facing = to_quat(turn);
        if (fresh) {
            ape.last_facing = ape.facing;
        }
        choose_motion(ape, files, man, length(man.vel), poses.replay, world.soccer.match.replay_freeze != 0);
        step_ape(ape, files);
        ape.pos = man.pos;
    }
}

// a man's ball, see-through in his team's kit. decomp2: futsal_draw_player_ball
static void draw_man_ball(const SoccerView& view, const ManSeen& man, Vec3 pos, int kit, bool far, Scene& scene) {
    ModelDraw draw;
    draw.transform = translation(pos);
    rotate_y(draw.transform, 0x2A80);
    rotate_x(draw.transform, 0x2680);
    translate(draw.transform, {0, -0.5f, 0});
    draw.model = view.first + gloss_model;
    const Mtx gloss = draw.transform;
    Mtx ball = multiply(translation(pos), to_mtx(man.ball_rot));
    translate(ball, {0, -0.5f, 0});
    draw.transform = ball;
    draw.colour.a = 0.4f;
    draw.sort = Sort::all;
    for (int half = 0; half < 2; ++half) {
        draw.model = view.kits + kit * 4 + (far ? 2 : 0) + half;
        scene.models.push_back(draw);
    }
    draw.colour.a = 1;
    draw.transform = gloss;
    draw.model = view.first + gloss_model;
    scene.models.push_back(draw);
}

void draw_soccer(const SoccerView& view, const World& world, const SoccerPoses& poses, float part, Scene& scene) {
    if (view.first < 0) {
        return;
    }
    // the ball, squashed as it bounces. decomp2: futsal_draw
    {
        const float squash = poses.replay ? 1.0f : soccer_ball_squash(world.soccer);
        const float width = square_root(1.0f / squash);
        Mtx place = translation(poses.ball_pos);
        scale(place, {width, squash, width});
        place = multiply(place, to_mtx(poses.ball_rot));
        add_model(scene, view.first + ball_model, place, Sort::all);
        Mtx shadow = translation({poses.ball_pos.x, 0.025f, poses.ball_pos.z});
        scale(shadow, {0.5f, 1, 0.5f});
        add_model(scene, view.first + shadow_model, shadow, Sort::all);
    }

    // the men. decomp2: futsal_draw, futsal_pick_lods
    const float tan_y = std::tan(scene.fov_y * 0.5f * 3.14159265f / 180.0f);
    for (int i = 0; i < soccer_men; ++i) {
        const ManSeen man = see_man(world, poses, i);
        const Ape& ape = view.apes[i];
        if (!man.active || view.ape_chara[i] < 0) {
            continue;
        }
        const Vec3 at = man.pos;
        Mtx turn = to_mtx(slerp(ape.last_facing, ape.facing, part));
        Mtx ape_place = multiply(translation(at), turn);
        draw_ape(ape, view.cast.characters[view.ape_chara[i]], ape_place, part, scene);
        const Vec3 seen = transform_point(scene.camera, at);
        const float size = seen.z < -tiny ? 0.5f / (-seen.z * tan_y) : 100.0f;
        if (size > 1.2f) {
            continue; // behind the camera or too near: no ball
        }
        const int team = man.team & 1;
        const int kit = man.keeper ? 8 + team : (team_chara(world, team) & 3) + team * 4;
        draw_man_ball(view, man, at, kit, size <= 0.2f, scene);
        add_model(scene, view.first + shadow_model, translation({at.x, 0.055f, at.z}), Sort::none);
    }
}
