// Game 2's flat mirrors: the stage drawn reflected in a plane into a 640x448 picture, shown on the
// stage's reflective models from the screen. decomp2: rend_efc_mirror.c (the flat mirror),
// rend_efc.c g_init_rendefc_for_stage
#include "view/stage2_mirror.hpp"

#include "math/mtx.hpp"
#include "stage/stage_file.hpp"
#include "view/draw.hpp"
#include "view/view.hpp"

#include <cmath>

static constexpr std::uint32_t group_size = 0x49C; // a group in the stage file
static constexpr std::uint32_t mirror_size = 0xC;  // decomp2: struct StageMirror
// decomp2: rend_efc_flat_mirror_init: 640x448, the EFB's, with no reflection plane to shrink it
static constexpr int picture_width = 640, picture_height = 448;

// decomp2: the groups' reflective models (Stage group 0x84 count, 0x88 list)
std::vector<StageMirror2> read_mirrors2(const Disc& disc, int stage) {
    std::vector<StageMirror2> out;
    char path[64];
    std::snprintf(path, sizeof path, "stage/STAGE%03d.lz", stage);
    std::vector<std::uint8_t> bytes;
    std::string error;
    if (!disc_read_lz(disc, path, bytes, error)) {
        return out;
    }
    StageFile file = {bytes};
    const std::uint32_t groups = read_count(file, 8, group_size);
    for (std::uint32_t g = 0; g < groups && !file.bad; ++g) {
        const std::uint32_t at = read_u32(file, 0xC) + g * group_size;
        const std::uint32_t count = read_count(file, at + 0x84, mirror_size);
        std::uint32_t from = read_u32(file, at + 0x88);
        for (std::uint32_t i = 0; i < count && !file.bad; ++i, from += mirror_size) {
            out.push_back({static_cast<int>(g), read_name(file, from)});
        }
    }
    return file.bad ? std::vector<StageMirror2>{} : out;
}

static Mtx between(const Mtx& from, const Mtx& to, float part) {
    Mtx out;
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 4; ++column) {
            out.m[row][column] = from.m[row][column] + (to.m[row][column] - from.m[row][column]) * part;
        }
    }
    return out;
}

// is a ball in the camera's space in the view at all. decomp2: g_is_sphere_visible
static bool sphere_in_view(Vec3 centre, float radius, float tan_half, float aspect) {
    if (-centre.z + radius < 0.1f) {
        return false;
    }
    const float across = tan_half * aspect;
    return std::fabs(centre.x) - across * -centre.z <= radius * std::sqrt(1 + across * across) &&
           std::fabs(centre.y) - tan_half * -centre.z <= radius * std::sqrt(1 + tan_half * tan_half);
}

void draw_stage2_mirrors(View& view, const Stage& stage, const World& last, const World& world, int player,
                         const Mtx& untilt, float part, float aspect, const EffectViewer& seen, Scene& scene) {
    // decomp2: g_init_rendefc_for_stage: the main game's stages (Story, Challenge, Practice, Competition)
    // with a mirror list in their header
    const Stage2View& stage2 = view.stage2;
    if (world.screen != Screen::stage || stage.mirrors.empty() || stage2.mirrors.empty() || scene.mirrored ||
        static_cast<int>(scene.pictures.size()) >= max_made_pictures ||
        static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return;
    }
    // only while one is in view: the original draws the reflection whenever the stage has mirrors
    const float tan_half = std::tan(scene.fov_y * 3.14159265f / 360);
    bool seen_any = false;
    for (const StageMirror2& one : stage2.mirrors) {
        const PlaceModel model = find_model(stage2.base, one.name);
        if (model.id < 0 || one.group >= static_cast<int>(stage.groups.size())) {
            continue;
        }
        const Mtx place = between(last.groups[one.group].transform, world.groups[one.group].transform, part);
        const Vec3 centre = transform_point(multiply(scene.camera, place), model.centre);
        seen_any = seen_any || sphere_in_view(centre, model.radius, tan_half, aspect);
    }
    if (!seen_any) {
        return;
    }

    // the plane: level, at the first header mirror's middle (the original's loop never moves past the
    // first, so a missing first one leaves it at 0). decomp2: rend_efc_flat_mirror_init
    const PlaceModel first = find_model(stage2.base, stage.mirrors.front());
    const Vec3 plane_pos = {0, first.id >= 0 ? first.centre.y : 0.0f, 0};
    const Mtx mirror = mirror_about(plane_pos, {0, 1, 0});

    // the scene reflected: the background, items, stage objects, effects and balls; not the stage
    // (g_draw_stage draws nothing while polyDisp has the mirror's flag 4). GX has no clip plane, so
    // what is under it is drawn whole. decomp2: make_flat_mirror_texture
    const int index = static_cast<int>(scene.pictures.size());
    {
        Scene picture;
        picture.size[0] = picture_width;
        picture.size[1] = picture_height;
        picture.aspect = -1; // the view's whole picture, squashed into the EFB's
        picture.mirrored = true;
        picture.camera = multiply(scene.camera, mirror);
        picture.plane_pos = plane_pos;
        picture.plane_normal = {0, 0, 0};
        picture.balls_over_plane = true;
        picture.fov_y = scene.fov_y;
        picture.near_z = 0.1f;
        picture.far_z = 20000;
        const bool background_only = view.stage2.background_only;
        view.stage2.background_only = true;
        draw_stage2(stage2, stage, last, world, untilt, part, picture);
        view.stage2.background_only = background_only;
        const std::size_t things = picture.models.size();
        draw_things(view.things2, stage2.base, stage, last, world, untilt, part, picture);
        draw_monkeys(view.monkeys, last, world, player, part, picture);
        draw_ball_apes(view.apes, last, world, player, part, picture);
        draw_effects(view.effects, part, picture,
                     {player, seen.moved, multiply(seen.step_from, mirror), multiply(seen.step_to, mirror), seen.aspect});
        for (std::size_t m = things; m < picture.models.size(); ++m) {
            picture.models[m].light_mask = 1; // the stage's, not its background's
        }
        scene.pictures.push_back(std::move(picture));
    }

    // the reflective models, each group's in its place, with the reflection over their own layers.
    // decomp2: draw_flat_mirror_surface, flat_mirror_tev_callback
    const int surface = static_cast<int>(scene.surfaces.size());
    Surface& over = scene.surfaces.emplace_back();
    over.kind = SurfaceKind::flat_mirror;
    over.pictures[0] = made_picture(index);
    for (const StageMirror2& one : stage2.mirrors) {
        const PlaceModel model = find_model(stage2.base, one.name);
        if (model.id < 0 || one.group >= static_cast<int>(stage.groups.size())) {
            continue;
        }
        const Mtx place = between(last.groups[one.group].transform, world.groups[one.group].transform, part);
        ModelDraw& draw = add_model(scene, model.id, place, Sort::none);
        draw.light_mask = 1;
        draw.surface = surface;
    }
}

// decomp2: rend_efc_wavy_mirror_init
float wavy_mirror_alpha(int stage) {
    switch (stage) {
    case 138:
    case 139:
    case 140:
        return 0x40 / 255.0f;
    case 159:
    case 179:
        return 0x20 / 255.0f;
    default:
        return 0x60 / 255.0f;
    }
}

// decomp2: make_wavy_mirror_texture
float wavy_mirror_height(int stage) {
    switch (stage) {
    case 138:
    case 139:
    case 140:
        return -0.4f;
    case 159:
    case 179:
        return -0.39f;
    default:
        return 0.02f;
    }
}
