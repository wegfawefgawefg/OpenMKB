// The amusement park: the planes' shadow, rendered from the light each frame and laid on the stage.
// decomp2: bg_park.c, background.c g_draw_bg_model_shadows, shadow.c
#include "view/theme2_park.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/draw.hpp"
#include "view/stage2_view.hpp"
#include "view/theme2_lava.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

// the picture: 64x128 I4 in GX, drawn at twice that
static constexpr int picture_width = 128, picture_height = 256;
// decomp2: g_draw_bg_model_shadows' params
static constexpr float light_back = 15; // the light this far back along its way from the middle
static constexpr float min_size = 0.075f, max_size = 0.1f;

void start_park(ParkView& park, const StageView& base, const Stage& stage) {
    park = {};
    if (stage.id == 229 || stage.id == 30) {
        return;
    }
    for (const bool foreground : {false, true}) {
        const std::vector<BackgroundObject>& list = foreground ? stage.foreground : stage.background;
        for (std::size_t i = 0; i < list.size(); ++i) {
            if (!list[i].model.starts_with("PAR_PLANE") || park.plane_count >= static_cast<int>(park.planes.size())) {
                continue;
            }
            const PlaceModel model = find_model(base, list[i].model);
            if (model.id < 0) {
                continue;
            }
            park.planes[park.plane_count++] = {foreground, static_cast<std::uint16_t>(i), model};
        }
    }
}

static Vec3 normalised(Vec3 v) {
    const float size = std::sqrt(dot(v, v));
    return size > 0 ? v * (1 / size) : v;
}

// decomp: C_MTXLookAt
static Mtx look_at(Vec3 eye, Vec3 up, Vec3 target) {
    const Vec3 look = normalised(eye - target);
    const Vec3 right = normalised(cross(up, look));
    const Vec3 top = cross(look, right);
    Mtx out = identity();
    const Vec3 rows[3] = {right, top, look};
    for (int row = 0; row < 3; ++row) {
        out.m[row][0] = rows[row].x;
        out.m[row][1] = rows[row].y;
        out.m[row][2] = rows[row].z;
        out.m[row][3] = -dot(rows[row], eye);
    }
    return out;
}

// where a plane is now, as the original places a background object (without the background's tilt)
static Mtx plane_place(const ParkPlane& plane, const Stage& stage, float seconds, bool& shown,
                       float& radius) {
    const std::vector<BackgroundObject>& list = plane.foreground ? stage.foreground : stage.background;
    const BackgroundObject& object = list[plane.object];
    const BackgroundPose2 pose = pose_background2(object, seconds);
    shown = (object.flags & 1) != 0;
    radius = plane.model.radius * pose.size.x;
    Mtx place = placed(pose.pos, pose.rot);
    scale(place, pose.size);
    return place;
}

void draw_park_shadow(const ParkView& park, const StageView& base, const Stage& stage, float seconds,
                      Scene& scene) {
    if (park.plane_count == 0 || split_view(scene) || base.lights.empty() ||
        static_cast<int>(scene.pictures.size()) >= max_made_pictures) {
        return;
    }
    // the light's turn: its way is the turn's z, and its up the turn's y
    const Vec3 way = normalised(base.lights[0].direction);
    const float flat = std::sqrt(way.x * way.x + way.z * way.z);
    const Vec3 up = flat > 0 ? Vec3{-way.x * way.y / flat, flat, -way.z * way.y / flat} : Vec3{0, 0, 1};

    // a box round the planes that are shown, then a ball round all of them from its middle
    std::array<Mtx, 8> places;
    std::array<float, 8> radii;
    Vec3 low = {20000, 20000, 20000}, high = {-20000, -20000, -20000};
    for (int i = 0; i < park.plane_count; ++i) {
        bool shown = false;
        places[i] = plane_place(park.planes[i], stage, seconds, shown, radii[i]);
        if (!shown) {
            continue;
        }
        const Vec3 centre = transform_point(places[i], park.planes[i].model.centre);
        const float radius = radii[i];
        low = {std::min(low.x, centre.x - radius), std::min(low.y, centre.y - radius), std::min(low.z, centre.z - radius)};
        high = {std::max(high.x, centre.x + radius), std::max(high.y, centre.y + radius), std::max(high.z, centre.z + radius)};
    }
    if (low.x > high.x) {
        return;
    }
    const Vec3 middle = (low + high) * 0.5f;
    float radius = 0;
    for (int i = 0; i < park.plane_count; ++i) {
        const Vec3 centre = transform_point(places[i], park.planes[i].model.centre);
        radius = std::max(radius, radii[i] + length(centre - middle));
    }
    const Vec3 light = middle - way * light_back;
    const float reach = 2 * radius;

    // how big it looks: nothing when small. decomp2: shadow_calc_size; then u_draw_ball_shadow's, with
    // the radius fn_1_709A8 widened to the picture's edge
    const Vec3 seen = transform_point(scene.camera, middle);
    const float distance = length(seen);
    const float tan_half = std::tan(scene.fov_y * 3.14159265f / 360);
    const Vec3 far_middle = transform_point(scene.camera, middle + way * (0.5f * reach));
    if ((distance > 0 && radius / (distance * tan_half) < min_size) || far_middle.z > 0.5f * reach) {
        return;
    }
    const float edge = radius * static_cast<float>(picture_width + 4) / picture_width;
    const float size = distance > 0 ? edge / (distance * tan_half) : 1000;
    float strength = std::clamp((size - min_size) / (max_size - min_size), 0.0f, 1.0f);
    if (scene.fog.on) {
        const float depth = -seen.z;
        if (depth > scene.fog.end) {
            return;
        }
        if (depth > scene.fog.start) {
            strength *= 1 - (depth - scene.fog.start) / (scene.fog.end - scene.fog.start);
        }
    }

    // the planes from the light, white on black. decomp2: fn_1_709A8, fn_1_70DAC
    const Mtx view = look_at(middle - way * (2 * edge), up, middle);
    const int picture = static_cast<int>(scene.pictures.size());
    Scene& drawn = scene.pictures.emplace_back();
    drawn.size[0] = picture_width;
    drawn.size[1] = picture_height;
    drawn.camera = view;
    drawn.ortho[0] = -edge; // GX's ortho of left r, right -r, top -r, bottom r
    drawn.ortho[1] = -edge;
    drawn.near_z = 0.1f;
    drawn.far_z = 20000;
    drawn.clear_colour = {0, 0, 0, 1};
    for (int i = 0; i < park.plane_count; ++i) {
        ModelDraw& plane = add_model(drawn, park.planes[i].model.id, places[i], Sort::none);
        plane.add = {1, 1, 1, 1};
        plane.fog = false;
    }

    // laid on the stage from the light, fading along its reach. decomp2: u_draw_ball_shadow's type 1
    Shadow& shadow = scene.shadows.emplace_back();
    shadow.picture = made_picture(picture);
    const Mtx from_light = look_at(light, up, middle);
    const float across = 0.5f / edge;
    const float light_distance = length(middle - light);
    Mtx place = {};
    for (int column = 0; column < 4; ++column) {
        place.m[0][column] = -across * from_light.m[0][column];
        place.m[1][column] = across * from_light.m[1][column];
        place.m[2][column] = -0.875f / reach * from_light.m[2][column];
    }
    place.m[0][3] += 0.5f;
    place.m[1][3] += 0.5f;
    place.m[2][3] += 0.125f - 0.875f * light_distance / reach;
    shadow.place = place;
    // decomp2: 0.75 x (1 - the background's ambient), in bytes, times how strong
    const Colour& ambient = base.ambient;
    const auto byte = [](float value) { return std::floor(std::clamp(value, 0.0f, 255.0f)); };
    shadow.colour = {byte(byte(255 * 0.75f * (1 - ambient.r)) * strength) / 255,
                     byte(byte(255 * 0.75f * (1 - ambient.g)) * strength) / 255,
                     byte(byte(255 * 0.75f * (1 - ambient.b)) * strength) / 255, 1};
}
