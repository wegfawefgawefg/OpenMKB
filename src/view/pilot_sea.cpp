// Target's sea: the scene mirrored in it, bent by three wave pictures sliding over it, with the sun's
// glint. decomp: bg_pilot.c, rend_efc_3.c
#include "view/background.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/draw.hpp"
#include "view/stage_view.hpp"
#include "world/world.hpp"

#include <cmath>

// decomp: make_pilot_sea_ripple_texture's 256x256 view
static constexpr int wave_picture_size = 256;

static const BackgroundObject& sea_object(const Stage& stage, int index, bool& foreground) {
    const int behind = static_cast<int>(stage.background.size());
    foreground = index >= behind;
    return foreground ? stage.foreground[index - behind] : stage.background[index];
}

// decomp: bg_pilot_init
void start_pilot_sea(StageView& view, const Renderer& renderer) {
    Background& place = view.place;
    for (std::size_t i = 0; i < place.objects.size(); ++i) {
        if (place.objects[i].look == ObjectLook::sea) {
            place.sea = static_cast<int>(i); // decomp: bg_pilot_obj_find_proc keeps the last
        }
    }
    place.sea_mask = find_model(view, "PIL_SEA_MASK");
    const PlaceModel waves = find_model(view, "PIL_IND_MAP_A");
    const PlaceModel glint = find_model(view, "PIL_WATER_SPEC");
    place.wave_picture = waves.id >= 0 ? renderer_model_texture(renderer, waves.id) : no_texture;
    place.glint_picture = glint.id >= 0 ? renderer_model_texture(renderer, glint.id) : no_texture;
    // decomp: bg_pilot_model_find_proc's PIL_IND_MAP_B, PIL_IND_MAP_C and PIL_HAMON_*
    place.ripples = {};
    place.next_ripple = 0;
    place.ripple_due = {};
    place.ripple_model_count = 0;
    for (const auto& [name, model] : view.models) {
        const bool ripple = name == "PIL_IND_MAP_B" || name == "PIL_IND_MAP_C" || name.rfind("PIL_HAMON_", 0) == 0;
        if (ripple && model.id >= 0 && model.radius > 0 && place.ripple_model_count < 8) {
            place.ripple_models[place.ripple_model_count++] = model;
        }
    }
    static constexpr float speeds[3][2] = {
        {0.0013888889f, 0.0023809525f}, {0.0042735045f, 0.0055555557f}, {0.0042735045f, 0.0055555557f}};
    static constexpr float sizes[3] = {0.0033333334f, 0.0125f, 0.05f};
    for (int k = 0; k < 3; ++k) {
        SeaWave& wave = place.waves[k];
        wave.pos = {roll(place.seed), roll(place.seed), roll(place.seed)};
        const Vec3 vel = {speeds[k][0] * (0.8f + 0.4f * roll(place.seed)),
                          speeds[k][1] * (0.8f + 0.4f * roll(place.seed)), 0};
        Mtx turn = identity();
        rotate_z(turn, static_cast<int>(roll(place.seed) * 32767));
        wave.vel = transform_vector(turn, vel);
        wave.size[0] = sizes[k] * (0.95f + 0.1f * roll(place.seed));
        wave.size[1] = sizes[k] * (0.95f + 0.1f * roll(place.seed));
        wave.turn = k == 0 ? static_cast<int>(roll(place.seed) * 32767)
                           : static_cast<int>(4096 * roll(place.seed)) + 0x1000 + place.waves[k - 1].turn;
        wave.last = wave.pos;
    }
}

// a ripple where the ball skims the sea, more the faster and lower it goes
static void spawn_ripple(Background& place, const Ball& ball, float& due) {
    const float height = std::abs(ball.pos.y);
    float strength = length(ball.vel) * (4 / (1 + height)) - 0.1f;
    if (strength <= 0) {
        return;
    }
    due += strength;
    if (due <= 1 || place.ripple_model_count == 0) {
        return;
    }
    due = 0;
    strength = std::min(strength, 0.5f);
    SeaRipple& ripple = place.ripples[place.next_ripple--];
    if (place.next_ripple < 0) {
        place.next_ripple = max_sea_ripples - 1;
    }
    ripple.life = static_cast<int>(60 * (0.5f + roll(place.seed) * strength * 2));
    ripple.pos = {ball.pos.x + 3 * ball.vel.x * height, 0, ball.pos.z + 3 * ball.vel.z * height};
    ripple.vel = {0.5f * ball.vel.x, 0, 0.5f * ball.vel.z};
    const int pick = static_cast<int>(roll(place.seed) * 32767) % place.ripple_model_count;
    const PlaceModel& model = place.ripple_models[pick];
    ripple.model = model.id;
    ripple.size = 1 / model.radius;
    ripple.grow = ripple.size * ((1 + roll(place.seed)) * strength * 0.55f);
    ripple.turn = static_cast<Angle>(static_cast<int>(roll(place.seed) * 32767));
    ripple.spin = static_cast<Angle>(16384 * (roll(place.seed) - 0.5f));
    ripple.bright = 0.2f;
}

// decomp: rend_efc_pilot_sea_main
static void step_ripples(Background& place, const World& world) {
    static_assert(max_players <= 8);
    for (int i = 0; world.screen == Screen::target && i < max_players; ++i) {
        if (world.target.fliers[i].in) {
            spawn_ripple(place, world.balls[i], place.ripple_due[i]);
        }
    }
    for (SeaRipple& ripple : place.ripples) {
        if (ripple.life == 0) {
            continue;
        }
        ripple.last_pos = ripple.pos;
        ripple.last_size = ripple.size;
        ripple.last_turn = ripple.turn;
        ripple.last_bright = ripple.bright;
        ripple.vel = ripple.vel * 0.92f;
        ripple.pos = ripple.pos + ripple.vel;
        ripple.spin = static_cast<Angle>(ripple.spin - (ripple.spin >> 7));
        ripple.turn = static_cast<Angle>(ripple.turn + ripple.spin);
        ripple.grow *= 0.99f;
        ripple.size += ripple.grow;
        ripple.life -= 1;
        if (ripple.life < 60) {
            ripple.bright *= static_cast<float>(ripple.life) / static_cast<float>(ripple.life + 1);
        } else {
            ripple.bright += 0.3f * (1 - ripple.bright);
        }
    }
}

// decomp: bg_pilot_main
void step_pilot_sea(Background& place, const World& world) {
    if (place.sea < 0) {
        return;
    }
    for (SeaWave& wave : place.waves) {
        wave.last = wave.pos;
        wave.pos = wave.pos + wave.vel;
    }
    step_ripples(place, world);
}

// the ripples, drawn over the waves whatever is in front. decomp: draw_pilot_sea_ripples
static void draw_ripples(const Background& place, const Mtx& sea, float part, Scene& waves) {
    for (const SeaRipple& ripple : place.ripples) {
        if (ripple.life == 0) {
            continue;
        }
        const float size = ripple.last_size + (ripple.size - ripple.last_size) * part;
        const float bright = 0.8f * (ripple.last_bright + (ripple.bright - ripple.last_bright) * part);
        const auto turn = static_cast<Angle>(ripple.turn - ripple.last_turn);
        Mtx at = multiply(sea, translation(ripple.last_pos + (ripple.pos - ripple.last_pos) * part));
        rotate_x(at, -0x4000);
        rotate_z(at, static_cast<int>(ripple.last_turn + static_cast<float>(turn) * part));
        scale(at, {size, size, size});
        ModelDraw& draw = add_model(waves, ripple.model, at, Sort::none);
        draw.depth_test = false;
        draw.depth_write = false;
        draw.fog = false;
        draw.colour = {bright, bright, bright, bright};
    }
}

// decomp: make_pilot_sea_reflection's work->unk50
bool pilot_sea_place(const StageView& view, const Stage& stage, const Mtx& base, Vec3 eye, Mtx& sea) {
    const Background& place = view.place;
    if (place.sea < 0 || place.objects[place.sea].model.id < 0) {
        return false;
    }
    bool foreground = false;
    const BackgroundObject& object = sea_object(stage, place.sea, foreground);
    sea = multiply(foreground ? identity() : base, placed(object.pos, object.rot));
    scale(sea, object.scale);
    if (inverse_point(sea, eye).y < 0) { // seen from under it
        rotate_z(sea, 0x8000);
    }
    return true;
}

// the rows of the SDK's C_MTXLookAt
static Mtx look_at(Vec3 eye, Vec3 up, Vec3 target) {
    Vec3 look = eye - target;
    normalize(look);
    Vec3 right = cross(up, look);
    normalize(right);
    const Vec3 above = cross(look, right);
    Mtx m = identity();
    const Vec3 rows[3] = {right, above, look};
    for (int row = 0; row < 3; ++row) {
        m.m[row][0] = rows[row].x;
        m.m[row][1] = rows[row].y;
        m.m[row][2] = rows[row].z;
        m.m[row][3] = -dot(rows[row], eye);
    }
    return m;
}

static void copy_rows(const Mtx& from, float (&to)[4], int row) {
    for (int column = 0; column < 4; ++column) {
        to[column] = from.m[row][column];
    }
}

// the sun's glint, projected from where the sun is mirrored in the sea, onto the sea's own
// places (GX_TG_POS). decomp: bg_pilot_draw's work->unkB0
static Mtx glint_place(const StageView& view, const Mtx& sea, Vec3 eye) {
    const Vec3 origin = {sea.m[0][3], sea.m[1][3], sea.m[2][3]};
    const Vec3 up = transform_vector(sea, {0, 1, 0});
    // the background light's pitch, its turn put at 0x6800
    const float dip = view.lights.empty() ? 0 : -view.lights[0].direction.y;
    Mtx turn = identity();
    rotate_y(turn, 0x6800);
    const Vec3 light = transform_vector(turn, {0, -dip, std::sqrt(std::max(0.0f, 1 - dip * dip))});
    const Vec3 mirrored = (light + up * (-2 * dot(up, light))) * -1.0f;
    const float reach = dot(eye - origin, up) * dot(mirrored, up);
    Vec3 way = mirrored;
    normalize(way);
    const Vec3 from = eye + way * reach;
    Mtx place = translation({0.5f, 0.5f, 0});
    const float size = std::abs(reach) > 1e-6f ? 0.5f / (4 * reach) : 0;
    scale(place, {size, size, size});
    place = multiply(place, look_at(from, up, from + light));
    return multiply(place, inverse(sea));
}

// decomp: bg_pilot_draw, make_pilot_sea_ripple_texture, draw_pilot_sea_waves
void draw_pilot_sea(const StageView& view, const Stage& stage, const Mtx& base, float part, Scene& scene) {
    const Background& place = view.place;
    Mtx sea;
    if (!pilot_sea_place(view, stage, base, scene_eye(scene), sea)) {
        return;
    }
    const ModelId model = place.objects[place.sea].model.id;
    const bool room = static_cast<int>(scene.pictures.size()) < max_made_pictures &&
                      static_cast<int>(scene.surfaces.size()) < max_surfaces && place.sea_mask.id >= 0 &&
                      place.wave_picture != no_texture && place.glint_picture != no_texture;
    if (!room) {
        add_model(scene, model, sea, Sort::translucent).sort_offset = 400;
        return;
    }

    // the waves seen from the eye, squashed into a square
    const int picture = static_cast<int>(scene.pictures.size());
    Scene& waves = scene.pictures.emplace_back();
    waves.size[0] = waves.size[1] = wave_picture_size;
    waves.aspect = -1;
    waves.camera = scene.camera;
    waves.fov_y = scene.fov_y;
    waves.near_z = 0.1f;
    waves.far_z = 20000;
    waves.clear_colour = {128.0f / 255, 128.0f / 255, 128.0f / 255, 1}; // bends nothing
    waves.ambient = scene.ambient;
    waves.lights = scene.lights;
    Surface& three = waves.surfaces.emplace_back();
    three.kind = SurfaceKind::three_waves;
    three.pictures[0] = place.wave_picture;
    const Mtx to_sea = inverse(sea);
    for (int k = 0; k < 3; ++k) {
        const SeaWave& wave = place.waves[k];
        Mtx at = translation(wave.last + (wave.pos - wave.last) * part);
        scale(at, {wave.size[0], wave.size[1], 1});
        rotate_z(at, wave.turn);
        rotate_x(at, 0x4000);
        at = multiply(at, to_sea);
        Mtx& rows = k == 0 ? three.place : three.bend_place;
        if (k < 2) {
            rows = at;
            continue;
        }
        copy_rows(at, three.layers[0], 0);
        copy_rows(at, three.layers[1], 1);
    }
    ModelDraw& mask = add_model(waves, place.sea_mask.id, sea, Sort::none);
    mask.surface = 0;
    mask.fog = false;
    draw_ripples(place, sea, part, waves);

    // the sea: its own look, plus the mirror and the glint
    const int index = static_cast<int>(scene.surfaces.size());
    Surface& surface = scene.surfaces.emplace_back();
    surface.kind = SurfaceKind::pilot_sea;
    surface.pictures[0] = made_picture(picture);
    surface.pictures[1] = place.glint_picture;
    surface.place = glint_place(view, sea, scene_eye(scene));
    surface.layers[0][0] = scene.rect[2];
    surface.layers[0][1] = scene.rect[3];
    ModelDraw& draw = add_model(scene, model, sea, Sort::none);
    draw.depth_write = false;
    draw.surface = index;
}
