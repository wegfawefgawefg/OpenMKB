#include "view/stage2_view.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/draw.hpp"

#include <algorithm>
#include <cmath>

static constexpr int shadow_disc_model = 103; // in common.gma

// where the shadows of stages 15 and 229 fall from, in group 1's place as the stage starts
static constexpr Vec3 shadow_spots[] = {
    {6.0f, 14.5f, -157.0f}, {-8.0f, 14.5f, -154.0f}, {-1.0f, 14.5f, -146.0f}, {5.0f, 14.5f, -136.0f},
    {-8.0f, 14.5f, -131.0f}, {6.0f, 14.5f, -120.0f}, {-6.0f, 14.5f, -119.0f}, {10.0f, 14.5f, -108.0f},
    {-1.0f, 14.5f, -108.0f}, {-10.0f, 14.5f, -102.0f}, {-1.0f, 14.5f, -94.0f}, {-10.0f, 14.5f, -87.0f},
    {6.0f, 14.5f, -84.0f}, {-4.0f, 14.5f, -78.0f}, {7.0f, 14.5f, -72.0f}, {-6.0f, 14.5f, -66.0f},
};

// the original scales the camera's matrix a little, which pulls a shadow toward the eye: about the eye here
static Mtx toward_eye(Vec3 eye, float amount) {
    Mtx out = translation(eye);
    scale(out, {amount, amount, amount});
    translate(out, eye * -1.0f);
    return out;
}

static Vec3 lerp(Vec3 from, Vec3 to, float part) {
    return from + (to - from) * part;
}

// a hand-placed shadow: depth tested, no depth written, its colour times `colour`, in place
static void add_shadow(ModelId model, const Mtx& at, Colour colour, Scene& scene) {
    ModelDraw& draw = add_model(scene, model, at, Sort::none);
    draw.colour = colour;
    draw.depth_write = false;
    draw.light_mask = 1;
}

// decomp2: g_handle_hardcoded_special_case_stages (30, 263, 15, 229, 320)
void draw_stage2_shadows(const Stage2View& view, const Stage& stage, const World& last, const World& world, float part,
                         ModelId common, Scene& scene) {
    const int id = stage.id;
    if (view.first < 0 || (id != 30 && id != 263 && id != 15 && id != 229 && id != 320)) {
        return;
    }
    const Vec3 eye = inverse_point(scene.camera, {0, 0, 0});
    const int turn = view.light_rot_y - 0x8000;
    // how far along the light a shadow goes for each unit it drops
    const int lean = 0x4000 - view.light_rot_x;
    const float slope = sine(lean) / cosine(lean);
    const std::size_t groups = std::min(stage.groups.size(), static_cast<std::size_t>(max_groups));

    // decomp2: g_smth_hardcoded_for_meltingpot: a dark disc under each group that has spheres
    if ((id == 30 || id == 263) && common >= 0) {
        const float drop = sine(static_cast<Angle>(0x8000 - view.light_rot_x));
        const float stretch = std::fabs(drop) > 1.1920928955078125e-07f ? 1.0f / drop : 100.0f;
        for (std::size_t i = 0; i < groups; ++i) {
            if (stage.groups[i].spheres.empty()) {
                continue;
            }
            Mtx at = toward_eye(eye, 0.95f);
            translate(at, lerp(last.groups[i].pos, world.groups[i].pos, part));
            rotate_y(at, turn);
            translate(at, {0, -2, -2 * slope});
            scale(at, {2.5f, 2.5f, 2.5f * stretch});
            rotate_x(at, 0x4000);
            add_shadow(common + shadow_disc_model, at, {0.4f, 0.4f, 0.4f, 0.4f}, scene);
        }
    }
    // decomp2: g_smth_hardcoded_for_totalitarianism_and_meltingpot: a shadow model dropped from 16 spots on group 1
    if ((id == 15 || id == 229) && groups > 1) {
        const Vec3 moved = lerp(last.groups[1].pos, world.groups[1].pos, part) - stage.groups[1].pos;
        const ModelId model = view.first + (id == 229 ? 52 : 6);
        for (Vec3 spot : shadow_spots) {
            spot = spot + moved;
            Mtx at = toward_eye(eye, 0.99f);
            translate(at, spot);
            rotate_y(at, turn);
            translate(at, {0, -spot.y, -spot.y * slope});
            add_shadow(model, at, {0, 0, 0, 0.5f}, scene);
        }
    }
    // decomp2: g_smth_hardcoded_for_trainworm_and_nintendo: stage model 79 under every group but the first
    if (id == 320) {
        for (std::size_t i = 1; i < groups; ++i) {
            const GroupPose& now = world.groups[i];
            const Vec3 pos = lerp(last.groups[i].pos, now.pos, part);
            Mtx at = toward_eye(eye, 0.99f);
            translate(at, pos);
            rotate_y(at, turn);
            translate(at, {0, -pos.y, -pos.y * slope});
            rotate_y(at, -turn);
            rotate_z(at, now.rot.z);
            rotate_y(at, now.rot.y);
            rotate_x(at, now.rot.x);
            rotate_y(at, 0x4000);
            switch (stage.groups[i].id) {
            case 1:
                translate(at, {0, 0, 1.4f});
                scale(at, {1.2f, 1.2f, 1.34f});
                break;
            case 2:
                translate(at, {0, 0, 1.4f});
                scale(at, {1.2f, 1.2f, 0.5f});
                break;
            default:
                scale(at, {1.2f, 1.2f, 1.2f});
                break;
            }
            add_shadow(view.first + 79, at, {0, 0, 0, 0.45f}, scene);
        }
    }
}

// stage 348's three shells (models 3, 4, 5 at y -8, 0, 8 in group 1's place) the ball is beyond, as the eye sees
// them, nearest the eye last; or (near) those it is on this side of. decomp2: st348_draw_shells_far_side,
// st348_draw_shells_near_side
static void shells348(Vec3 eye, Vec3 ball, bool near, std::vector<int>& out) {
    const auto put = [&](int model, bool far_side) {
        if (far_side != near) {
            out.push_back(model);
        }
    };
    if (eye.y > 8) {
        put(3, ball.y >= -8), put(4, ball.y >= 0), put(5, ball.y >= 8);
    } else if (eye.y > 0) {
        put(3, ball.y >= -8), put(4, ball.y >= 0), put(5, !(ball.y > 8));
    } else if (eye.y > -8) {
        put(5, !(ball.y > 8)), put(4, !(ball.y > 0)), put(3, ball.y >= -8);
    } else {
        put(5, !(ball.y > 8)), put(4, !(ball.y > 0)), put(3, !(ball.y > -8));
    }
}

// models 6 and 7 (split at x -40 and 40) with the shells between. decomp2: st348_draw_far_layer, st348_draw_near_layer
static std::vector<int> layer348(Vec3 eye, Vec3 ball, bool near) {
    std::vector<int> out;
    const auto put = [&](int model, bool far_side) {
        if (far_side != near) {
            out.push_back(model);
        }
    };
    if (eye.x > 40) {
        put(6, ball.x >= -40);
        shells348(eye, ball, near, out);
        put(7, ball.x >= 40);
    } else if (eye.x > -40) {
        out.push_back(6), out.push_back(7);
        shells348(eye, ball, near, out);
    } else {
        put(7, !(ball.x > 40));
        shells348(eye, ball, near, out);
        put(6, !(ball.x > -40));
    }
    return out;
}

// how far from the eye the sorting has a camera-space point (as the renderer's sort_slot)
static float sort_distance(Vec3 in_camera) {
    in_camera.z = std::min(in_camera.z, 0.0f);
    return std::sqrt(dot(in_camera, in_camera));
}

// decomp2: g_special_load_for_st348: the shells in two lots, sorted as if just beyond the ball and just before it
void draw_stage348_shells(const Stage2View& view, const Stage& stage, const World& last, const World& world,
                          int player, float part, Scene& scene) {
    if (view.first < 0 || stage.id != 348 || stage.groups.size() < 2 || player < 0 || player >= max_balls) {
        return;
    }
    const GroupPose& group = world.groups[1];
    Mtx turn = translation(lerp(last.groups[1].pos, group.pos, part));
    rotate_z(turn, group.rot.z);
    rotate_y(turn, group.rot.y);
    rotate_x(turn, group.rot.x);
    const Vec3 eye_world = inverse_point(scene.camera, {0, 0, 0});
    const Vec3 ball_world = lerp(last.balls[player].pos, world.balls[player].pos, part);
    const Vec3 eye = inverse_point(turn, eye_world);
    const Vec3 ball = inverse_point(turn, ball_world);
    Mtx place;
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 4; ++column) {
            const float from = last.groups[1].transform.m[row][column];
            place.m[row][column] = from + (group.transform.m[row][column] - from) * part;
        }
    }
    const Vec3 ball_in_camera = transform_point(scene.camera, ball_world);
    for (const bool near : {false, true}) {
        const float at = sort_distance(ball_in_camera * (near ? 0.9f : 1.1f));
        const std::vector<int> models = layer348(eye, ball, near);
        // in one sort slot the last put in is drawn first: put the lot in backwards
        for (auto m = models.rbegin(); m != models.rend(); ++m) {
            const ModelId id = view.first + *m;
            Vec3 centre = {0, 0, 0};
            for (const auto& [name, found] : view.base.models) {
                if (found.id == id) {
                    centre = found.centre;
                }
            }
            ModelDraw& draw = add_model(scene, id, place, Sort::all);
            draw.light_mask = 1;
            draw.sort_whole = true;
            draw.sort_offset = at - sort_distance(transform_point(scene.camera, transform_point(place, centre)));
        }
    }
}
