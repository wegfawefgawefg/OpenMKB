// What the effects look like.
#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/draw.hpp"
#include "view/effects.hpp"

#include <algorithm>
#include <cmath>

// a strip 1 across and 1 along y, bright at the top: a spark
static ModelId upload_line(Renderer& renderer) {
    ModelSet set;
    Model& line = set.models.emplace_back();
    for (int i = 0; i < 4; ++i) {
        ModelVertex vertex = {};
        vertex.position = {i % 2 ? 0.5f : -0.5f, i < 2 ? 0.0f : 1.0f, 0};
        vertex.normal = {0, 0, 1};
        const std::uint8_t bright[4] = {255, 255, 255, 255}, dim[4] = {96, 88, 8, 255};
        std::copy_n(i < 2 ? dim : bright, 4, vertex.colour);
        line.vertices.push_back(vertex);
    }
    line.indices = {0, 1, 2, 2, 1, 3};
    line.centre = {0, 0.5f, 0};
    line.radius = 1;
    ModelShape& shape = line.shapes.emplace_back();
    shape.index_count = 6;
    shape.cull = Cull::none;
    shape.translucent = true;
    shape.lit = shape.fog = false;
    shape.vertex_colours = true;
    shape.src = shape.dst = Factor::one;
    return renderer_upload_models(renderer, set);
}

// game 2's init/common.gma: the goal's sparkle (decomp2: effect_levitate_draw), the whole party
// ball and a paper piece (decomp2: open_goalbag)
static constexpr std::size_t common2_sparkle = 38, common2_party_ball = 62, common2_paper = 70;

void load_effects(Effects& effects, const std::map<std::string, ModelId>& common, const Disc& disc2,
                  Renderer& renderer) {
    const auto find = [&](const std::string& name) {
        const auto found = common.find(name);
        return found == common.end() ? -1 : found->second;
    };
    EffectModels& models = effects.models;
    effects.list.reserve(max_effects);
    models.line = upload_line(renderer);
    models.star = find("CRASH_STAR");
    models.star_light = find("CRASH_FLASH");
    models.disc = find("circle_white");
    models.glow = find("circle_white2");
    static constexpr const char* papers[5] = {"DEEPGREEN", "GREEN", "ORANGE", "RED", "YELLOW"};
    for (int i = 0; i < 5; ++i) {
        models.papers[i] = find(std::string("PAPER_PIECE_") + papers[i]);
    }
    for (int i = 0; i < 7; ++i) {
        models.flares[i] = find("LENSFLARE_" + std::to_string(i + 1) + "_NEW");
    }
    std::vector<std::uint8_t> gma, tpl;
    ModelSet common2;
    std::string error;
    if (disc_read(disc2, "init/common.gma", gma, error) && disc_read(disc2, "init/common.tpl", tpl, error) &&
        load_gma(gma, tpl, common2, error, 2) && common2.models.size() > common2_paper) {
        models.party_spread = common2.models[common2_party_ball].radius - common2.models[common2_paper].radius;
        const Model sparkle[1] = {common2.models[common2_sparkle]};
        models.sparkle2 = renderer_upload_models(renderer, just_models(common2, sparkle));
    }
}

// its z the normal, or its y
static Mtx lying(Vec3 pos, Vec3 normal, float size, bool y_up) {
    const Vec3 side = std::abs(normal.x) < 0.9f ? Vec3{1, 0, 0} : Vec3{0, 0, 1};
    const Vec3 a = with_length(cross(normal, side), 1);
    const Vec3 b = cross(normal, a);
    const Vec3 x = (y_up ? b : a) * size, y = (y_up ? normal : b) * size;
    const Vec3 z = (y_up ? a : normal) * size;
    return {{{x.x, y.x, z.x, pos.x}, {x.y, y.y, z.y, pos.y}, {x.z, y.z, z.z, pos.z}}};
}

static void add_light(Scene& scene, ModelId model, const Mtx& at, float r, float g, float b) {
    if (model < 0) {
        return;
    }
    ModelDraw& draw = add_model(scene, model, at, Sort::all);
    draw.colour = {r, g, b, 1};
    draw.depth_write = false;
}

// on the floor under it
static void add_floor_light(const EffectModels& models, const Effect& effect, float size, float r,
                            float g, float b, Scene& scene) {
    const Vec3 up = effect.floor_normal;
    const float height = dot(up, effect.pos - effect.floor);
    const Vec3 pos = effect.pos - up * (height - 0.02f);
    add_light(scene, models.disc, lying(pos, up, size, false), r, g, b);
}

// a streak along its way. decomp: effect_coli_particle_draw
static void draw_spark(const EffectModels& models, const Effect& spark, Vec3 pos, const EffectViewer& viewer,
                       Scene& scene) {
    const Vec3 eye = scene_eye(scene);
    const float depth = scene_depth(scene, pos);
    // not in the step it is made. decomp: effect_coli_particle_draw's u_otherTimer
    if (spark.age < 2) {
        return;
    }
    Vec3 moved = spark.vel;
    if (viewer.moved) {
        const Vec3 seen = transform_point(viewer.step_to, spark.pos) - transform_point(viewer.step_from, spark.last);
        moved = inverse_vector(scene.camera, seen);
    }
    const Vec3 tail = pos - moved * 1.5f;
    if (depth > 0.1f && length(moved) > 0.001f) {
        const float lines = depth > 3 ? 1.5f : 1.5f + 3 - depth; // of 480
        const float half_height = std::tan(scene.fov_y * 3.14159265f / 360) * depth;
        const Vec3 y = pos - tail;
        const Vec3 x = with_length(cross(y, eye - pos), lines * half_height / 240);
        const Vec3 z = with_length(cross(x, y), 1);
        add_light(scene, models.line,
                  {{{x.x, y.x, z.x, tail.x}, {x.y, y.y, z.y, tail.y}, {x.z, y.z, z.z, tail.z}}},
                  spark.colour.r, spark.colour.g, spark.colour.b);
    }
    if (spark.over_floor && spark.height > 0 && spark.height < 0.5f) {
        const float light = 0.5f / (1 + 2 * spark.height);
        add_floor_light(models, spark, (0.25f - 0.5f * spark.height) * spark.size,
                        spark.colour.r * light, spark.colour.g * light, spark.colour.b * light,
                        scene);
    }
}

// decomp: effect_colistar_particle_draw
static void draw_star(const EffectModels& models, const Effect& star, Vec3 pos, Scene& scene) {
    if (models.star < 0) {
        return;
    }
    Mtx at = translation(pos);
    rotate_y(at, star.turn[1]);
    rotate_x(at, star.turn[0]);
    rotate_z(at, star.turn[2]);
    scale(at, {star.size, star.size, star.size});
    add_model(scene, models.star, at, Sort::translucent);

    const float grown = star.size / star.end_size;
    if (grown > 0.1f) {
        const float light = std::min(0.6f * (0.5f + 0.5f * grown), 1.0f);
        Mtx flash = facing(scene, pos);
        rotate_z(flash, static_cast<int>(24576 * (pos.x + pos.y)));
        const float size = 0.4f * star.size;
        scale(flash, {size, size, size});
        add_light(scene, models.star_light, flash, light, light, light);
    }
    if (star.over_floor && star.height > 0 && star.height < 0.6f) {
        add_floor_light(models, star, (0.6f - star.height) * grown, 0.72f * grown, 0.63f * grown,
                        0.54f * grown, scene);
    }
}

// decomp: effect_coliflash_draw
static void draw_flash(const EffectModels& models, const Effect& flash, Scene& scene) {
    const float away = length(flash.pos - scene_eye(scene));
    if (away > 24 || models.glow < 0) {
        return;
    }
    const float light = flash.light * (away > 16 ? 0.125f * (24 - away) : 1);
    add_light(scene, models.glow, lying(flash.pos + flash.normal * 0.03f, flash.normal,
                                        2 * flash.size, false),
              light, light, light);
    Mtx at = facing(scene, flash.pos);
    const float size = 1.2f * flash.size;
    scale(at, {size, size, size});
    add_light(scene, models.glow, at, light, light, light);
}

// decomp: effect_paperfrag_draw
static void draw_paper(const Effect& paper, Vec3 pos, Scene& scene) {
    Mtx at = translation(pos);
    rotate_y(at, paper.turn[1]);
    rotate_x(at, paper.turn[0]);
    rotate_z(at, paper.turn[2]);
    scale(at, {paper.size, paper.size, paper.size});
    // one that would cover the lens fades instead
    const Vec3 seen = transform_point(scene.camera, pos);
    const float near = std::clamp((length(seen) - 0.6f) / 1.2f, 0.0f, 1.0f);
    if (near <= 0) {
        return;
    }
    const bool going = paper.steps < 12 || near < 1;
    ModelDraw& draw =
        add_model(scene, paper.model, at, going ? Sort::all : Sort::translucent);
    draw.colour.a = std::min(paper.steps < 12 ? static_cast<float>(paper.steps) / 12 : 1.0f, near);
}

// a sparkle facing the camera. decomp: effect_levitate_draw; decomp2: effect_levitate_draw
static void draw_twinkle(const Effect& twinkle, Vec3 pos, Scene& scene) {
    const float depth = scene_depth(scene, pos);
    if (twinkle.model < 0 || depth <= 1.1920929e-7f) {
        return;
    }
    const float half_fov = std::tan(scene.fov_y * 3.14159265f / 360);
    float size = twinkle.size;
    float alpha = 1;
    if (twinkle.period > 0) {
        // game 2's twinkles, keeping some of its size far off
        const float twinkle_at = static_cast<float>(twinkle.steps % twinkle.period) / static_cast<float>(twinkle.period);
        size *= (0.25f + 0.75f * twinkle_at) * std::sqrt(depth * half_fov / 0.57735027f);
        alpha = twinkle_at;
    } else {
        // game 1's grows in at the end, and keeps its size on the screen nearer than 2.5 and past 10
        size *= std::min(static_cast<float>(twinkle.steps) / 10, 1.0f);
        const float near = 1.443375673f / half_fov, far = 5.773502692f / half_fov;
        if (depth < near) {
            size *= depth / near;
        } else if (depth > far) {
            size *= depth / far;
        }
        if (twinkle.steps >= 56) {
            alpha = static_cast<float>(60 - twinkle.steps) / 4;
        }
    }
    Mtx at = facing(scene, pos);
    scale(at, {size, size, size});
    ModelDraw& draw = add_model(scene, twinkle.model, at, Sort::translucent);
    draw.colour.a = alpha;
    draw.depth_write = false;
}

void draw_effects(const Effects& effects, float part, Scene& scene, const EffectViewer& viewer) {
    for (const Effect& effect : effects.list) {
        if (effect.player >= 0 && viewer.player >= 0 && effect.player != viewer.player) {
            continue;
        }
        const Vec3 pos = effect.last + (effect.pos - effect.last) * part;
        if (scene.mirrored && dot(pos - scene.plane_pos, scene.plane_normal) < 0) {
            continue;
        }
        switch (effect.kind) {
        case EffectKind::spark:
            draw_spark(effects.models, effect, pos, viewer, scene);
            break;
        case EffectKind::star:
            draw_star(effects.models, effect, pos, scene);
            break;
        case EffectKind::flash:
            draw_flash(effects.models, effect, scene);
            break;
        case EffectKind::paper:
            if (effect.model >= 0) {
                draw_paper(effect, pos, scene);
            }
            break;
        case EffectKind::twinkle:
            draw_twinkle(effect, pos, scene);
            break;
        case EffectKind::mist: {
            Mtx at = facing(scene, pos);
            scale(at, {effect.size, effect.size, effect.size});
            const float light = effect.light * 0.4f;
            add_light(scene, effects.models.glow, at, effect.colour.r * light, effect.colour.g * light,
                      effect.colour.b * light);
            break;
        }
        case EffectKind::ripple: {
            // decomp: effect_bgstm_rainripple_draw
            const float close = std::clamp(0.5f * (6 - scene_depth(scene, pos)), 0.0f, 1.0f);
            if (scene.mirrored || close <= 0) {
                break;
            }
            ModelDraw& draw =
                add_model(scene, effect.model,
                          lying(pos + effect.normal * 0.02f, effect.normal, effect.size, true),
                          Sort::all);
            draw.colour.a = close * effect.light;
            draw.depth_write = false;
            break;
        }
        }
    }
}

// where the sun is, in level space; false for a place with none to look at.
// decomp: bg_jungle_init, bg_space_init
static bool find_sun(const StageView& view, Vec3& sun, float& size) {
    size = 1;
    switch (static_cast<Place>(view.background)) {
    case Place::jungle: {
        const Vec3 way = view.lights[0].direction;
        Mtx turn = identity();
        rotate_y(turn, arc_tangent(way.x, way.z));
        rotate_x(turn, 0xC00);
        sun = transform_vector(turn, {0, 0, -1e6f});
        return true;
    }
    case Place::space:
        size = 0.5f;
        switch (view.stage) {
        case 101:
            sun = {-913.7f, 464.7f, 1066.2f};
            break;
        case 105:
            sun = {-1005.8f, 469.1f, 974.0f};
            break;
        case 109:
            sun = {4200, 1407.3f, 0};
            break;
        case 112:
            sun = {2089, 718.6f, 10.6f};
            break;
        default:
            sun = {1350, 470, 0};
            break;
        }
        return true;
    default:
        return false;
    }
}

// spots on the line from the sun through the middle of the screen. decomp: lens_flare_draw
void draw_lens_flare(const EffectModels& models, const StageView& view, const Mtx& base,
                     Scene& scene) {
    struct Spot {
        float along, size;
        int model;
    };
    static constexpr Spot spots[13] = {
        {0.99f, 0.010993f, 7},   {0.663f, 0.004125f, 1},  {0.473f, 0.002475f, 6},
        {0.37f, 0.003135f, 6},   {0.304f, 0.001155f, 6},  {0.145f, 0.00132f, 4},
        {-0.141f, 0.000825f, 5}, {-0.288f, 0.001815f, 4}, {-0.353f, 0.00297f, 4},
        {-0.424f, 0.001155f, 4}, {-0.489f, 0.001155f, 3}, {-0.625f, 0.00363f, 2},
        {-0.729f, 0.006105f, 1}};
    Vec3 sun;
    float size = 1;
    if (!find_sun(view, sun, size)) {
        return;
    }
    const Vec3 at = transform_point(scene.camera, transform_point(base, sun));
    const float facing_it = -at.z / length(at);
    const float light = 0.99f * 3.41421f * (facing_it - 0.70711f);
    if (light <= 0) {
        return;
    }
    const Mtx to_world = inverse(scene.camera);
    for (const Spot& spot : spots) {
        const ModelId model = models.flares[spot.model - 1];
        if (model < 0) {
            continue;
        }
        const float closer = -0.11f / at.z * spot.along;
        Mtx place = translation({at.x * closer, at.y * closer, -0.11f});
        scale(place, {spot.size * size, spot.size * size, 1});
        ModelDraw& draw = add_model(scene, model, multiply(to_world, place), Sort::all);
        draw.colour = {light, light, light, 1};
        draw.sort_offset = -100;
        draw.depth_test = draw.depth_write = false;
    }
}
