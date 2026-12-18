// Monkey Bowling 2's own things in 3D: the lane in SPECIAL MODE's shapes, the door over the pins, the
// aim's marks along the lane and the trail behind the ball. decomp2: mini_bowling_stage.c
// (bowl_stage_draw, the deform functions), mini_bowling.c bowl_draw, mini_bowling_trail.c
#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/bowling_view.hpp"
#include "view/stage2_mirror.hpp"

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <map>

// stage 159's models
enum : int { flat_lane = 10, flat_mirror = 11, soft_lane = 14, soft_mirror = 16, start_mirror = 17 };
// m_bowl2.gma's
enum : int { rocket_door = 0, aim_start = 3, aim_mark = 4, trail_model = 5 };
static constexpr int max_chunk = 256; // a vertex's bone number is a byte
static constexpr int normals_from = 720; // the lane mesh's vertices before this keep their normals

// cuts a mesh into pieces of at most max_chunk vertices, each vertex its own bone, so that moving
// the bones moves the vertices
static void cut_lane(const Model& mesh, ModelSet& out, LaneMesh& lane) {
    for (const ModelVertex& vertex : mesh.vertices) {
        lane.rest.push_back(vertex.position);
        lane.normals.push_back(vertex.normal);
    }
    std::vector<LaneChunk>& chunks = lane.chunks;
    for (const ModelShape& shape : mesh.shapes) {
        Model piece;
        std::map<std::uint32_t, int> local;
        LaneChunk chunk;
        const auto flush = [&] {
            if (piece.indices.empty()) {
                return;
            }
            piece.name = mesh.name;
            piece.centre = mesh.centre;
            piece.radius = mesh.radius;
            piece.bone_count = static_cast<int>(chunk.verts.size());
            ModelShape drawn = shape;
            drawn.first_index = 0;
            drawn.index_count = static_cast<std::uint32_t>(piece.indices.size());
            piece.shapes = {drawn};
            chunk.model = static_cast<int>(out.models.size());
            out.models.push_back(piece);
            chunks.push_back(chunk);
            piece = {};
            local.clear();
            chunk = {};
        };
        for (std::uint32_t i = shape.first_index; i + 2 < shape.first_index + shape.index_count; i += 3) {
            int fresh = 0;
            for (std::uint32_t k = 0; k < 3; ++k) {
                fresh += local.count(mesh.indices[i + k]) == 0;
            }
            if (static_cast<int>(chunk.verts.size()) + fresh > max_chunk) {
                flush();
            }
            for (std::uint32_t k = 0; k < 3; ++k) {
                const std::uint32_t index = mesh.indices[i + k];
                auto found = local.find(index);
                if (found == local.end()) {
                    const int at = static_cast<int>(chunk.verts.size());
                    found = local.emplace(index, at).first;
                    chunk.verts.push_back(static_cast<int>(index));
                    ModelVertex vertex = mesh.vertices[index];
                    vertex.bones[0] = static_cast<std::uint8_t>(at);
                    vertex.weights[0] = 1;
                    for (int b = 1; b < 4; ++b) {
                        vertex.bones[b] = 0;
                        vertex.weights[b] = 0;
                    }
                    piece.vertices.push_back(vertex);
                }
                piece.indices.push_back(static_cast<std::uint32_t>(found->second));
            }
        }
        flush();
    }
}

// a quad whose four corners are bones 0 to 3, with the trail's picture. decomp2: bowl_trail_draw
static void add_trail_quad(const ModelSet& bowl2, ModelSet& out, ModelId& index) {
    if (static_cast<int>(bowl2.models.size()) <= trail_model || bowl2.models[trail_model].shapes.empty()) {
        return;
    }
    Model quad;
    quad.name = "BOW2_LOCUS_STRIP";
    quad.radius = 1000;
    quad.bone_count = 4;
    for (int corner = 0; corner < 4; ++corner) {
        ModelVertex vertex = {};
        vertex.normal = {0, 1, 0};
        std::fill_n(vertex.colour, 4, std::uint8_t{255});
        vertex.uv[0][0] = static_cast<float>(corner % 2);
        vertex.uv[0][1] = corner < 2 ? 0.0f : 1.0f / 31;
        vertex.bones[0] = static_cast<std::uint8_t>(corner);
        vertex.weights[0] = 1;
        quad.vertices.push_back(vertex);
    }
    quad.indices = {0, 1, 2, 2, 1, 3};
    ModelShape shape = bowl2.models[trail_model].shapes[0];
    shape.first_index = 0;
    shape.index_count = 6;
    shape.cull = Cull::none;
    shape.translucent = true;
    shape.lit = false;
    shape.src = Factor::src_alpha;
    shape.dst = Factor::one;
    quad.shapes = {shape};
    index = static_cast<int>(out.models.size());
    out.models.push_back(quad);
}

void load_bowling_view2(BowlingView& view, SetsAhead& ahead, const Disc& disc2, const ModelSet& bowl2,
                        Renderer& renderer) {
    std::string error;
    ModelSet stage, pieces;
    if (!take_set(ahead, disc2, bowling2_lane_gma, bowling2_lane_tpl, SetFormat::gma2, stage, error) ||
        static_cast<int>(stage.models.size()) <= soft_mirror) {
        SDL_Log("bowling 2 lane: %s", error.c_str());
        return;
    }
    cut_lane(stage.models[soft_lane], pieces, view.lane);
    cut_lane(stage.models[soft_mirror], pieces, view.lane_mirror);
    pieces.textures = stage.textures;
    ModelId quad = -1;
    // the trail's picture joins the lane's
    const int base = static_cast<int>(pieces.textures.size());
    add_trail_quad(bowl2, pieces, quad);
    if (quad >= 0) {
        for (ModelLayer& layer : pieces.models[static_cast<std::size_t>(quad)].shapes[0].layers) {
            layer.texture = layer.texture >= 0 ? layer.texture + base : layer.texture;
        }
        pieces.textures.insert(pieces.textures.end(), bowl2.textures.begin(), bowl2.textures.end());
    }
    const ModelId first = renderer_upload_models(renderer, pieces);
    if (first < 0) {
        view.lane = {};
        view.lane_mirror = {};
        return;
    }
    for (LaneMesh* mesh : {&view.lane, &view.lane_mirror}) {
        for (LaneChunk& chunk : mesh->chunks) {
            chunk.model += first;
        }
    }
    view.trail_quad = quad >= 0 ? first + quad : -1;
}

static ModelDraw& add(Scene& scene, ModelId model, const Mtx& transform, Sort sort) {
    ModelDraw& draw = scene.models.emplace_back();
    draw.model = model;
    draw.transform = transform;
    draw.sort = sort;
    draw.light_mask = 1; // the stage's light
    return draw;
}

// a lane mesh in the lane's shape; its models go on the end of scene.models. decomp2: the deform
// functions (each moves both meshes alike)
static void draw_mesh(const LaneMesh& mesh, const LaneShape& lane, Scene& scene) {
    std::vector<Mtx> moved(mesh.rest.size());
    for (std::size_t i = 0; i < mesh.rest.size(); ++i) {
        const Vec3 rest = mesh.rest[i];
        Vec3 to = rest, normal = {0, 1, 0};
        Mtx m = identity();
        if (deform_lane_point2(lane, rest, to, normal) && i >= normals_from) {
            m = to_mtx(quat_between(mesh.normals[i], normal));
        }
        moved[i] = multiply(multiply(translation(to), m), translation(-rest));
    }
    for (const LaneChunk& chunk : mesh.chunks) {
        const int first_bone = static_cast<int>(scene.bones.size());
        for (const int vertex : chunk.verts) {
            scene.bones.push_back(moved[static_cast<std::size_t>(vertex)]);
        }
        add(scene, chunk.model, identity(), Sort::none).first_bone = first_bone;
    }
}

static bool lane_flat(const BowlingView& view, const LaneShape& lane) {
    return lane.kind == 0 || lane.level < 0 || view.lane.chunks.empty() || view.lane_mirror.chunks.empty();
}

// decomp2: bowl_stage_draw
static void draw_lane(const BowlingView& view, const LaneShape& lane, ModelId stage_first, Scene& scene) {
    if (lane_flat(view, lane)) {
        if (stage_first >= 0) {
            add(scene, stage_first + flat_lane, identity(), Sort::none).shadows = true;
        }
        return;
    }
    const std::size_t from = scene.models.size();
    draw_mesh(view.lane, lane, scene);
    for (std::size_t m = from; m < scene.models.size(); ++m) {
        scene.models[m].shadows = true;
    }
}

// the lane's wavy mirror: the reflection at 0x20 alpha, bent by model 97's picture at the mirror's normal
// as the view sees it (rend_efc_mirror.c's wavy mirror on stage 159, the reflection made about y -0.39).
// decomp2: bowl_stage_draw_mirror, make_wavy_mirror_bump_texture, draw_wavy_mirror_surface
void draw_bowling2_mirror(const BowlingView& view, int watched, ModelId stage_first, TextureId bump, Scene& scene) {
    if (stage_first < 0 || scene.mirrored || static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return;
    }
    const int surface = static_cast<int>(scene.surfaces.size());
    Surface& wavy = scene.surfaces.emplace_back();
    wavy.kind = SurfaceKind::wavy_mirror;
    wavy.pictures[0] = bump;
    wavy.bend = wavy_mirror_alpha(bowling_stage2);
    // the view's turn, without its place
    for (int column = 0; column < 3; ++column) {
        wavy.place.m[0][column] = scene.camera.m[0][column];
        wavy.place.m[1][column] = scene.camera.m[1][column];
        wavy.bend_place.m[0][column] = scene.camera.m[2][column];
    }
    const std::size_t from = scene.models.size();
    add(scene, stage_first + start_mirror, identity(), Sort::none);
    const LaneShape lane = lane_shape(view.now.bowling, view.now.bowling.bowlers[watched]);
    if (lane_flat(view, lane)) {
        add(scene, stage_first + flat_mirror, identity(), Sort::none);
    } else {
        draw_mesh(view.lane_mirror, lane, scene);
    }
    for (std::size_t m = from; m < scene.models.size(); ++m) {
        scene.models[m].surface = surface;
    }
}

// how far the door over the pins has turned. decomp2: bowl_draw
static int door_turn(int steps) {
    if (steps == 0) {
        return 0;
    }
    if (steps < 60) {
        return to_int(243.2f * static_cast<float>(steps));
    }
    if (steps > 348.0) {
        return to_int(1216.0 * (360.0 - steps));
    }
    return 0x3900;
}

// the blue mark at the foul line and twenty yellow ones along the aim, over the lane's bumps
static void draw_aim(const BowlingView& view, const Bowler& bowler, const LaneShape& lane, Scene& scene) {
    if (view.first2 < 0 || (bowler.state != BowlerState::angle && bowler.state != BowlerState::power &&
                            bowler.state != BowlerState::run_up)) {
        return;
    }
    const Ball& ball = view.now.balls[static_cast<std::size_t>(&bowler - view.now.bowling.bowlers.data())];
    int tilt_a = 0, tilt_b = 0;
    lane_tilt2(lane, tilt_a, tilt_b);
    const float turn = static_cast<float>(tilt_b) + static_cast<float>(tilt_a) * bowler.angle;
    Vec3 dir = {-sine(to_int(turn)), 0, -sine(to_int(16384.0f + turn))};
    dir = dir * 3.3f;
    Vec3 pos = {ball.pos.x, 0, -15.86f};
    Mtx at = translation(pos);
    scale(at, {0.3f, 0.3f, 0.3f});
    add(scene, view.first2 + aim_start, at, Sort::translucent);
    const float t = static_cast<float>(view.now.tick & 0xF) / 16.0f;
    for (int i = 0; i < 20; ++i) {
        pos.x += dir.x * (i == 0 ? t : 1);
        pos.z += dir.z * (i == 0 ? t : 1);
        pos.y = 2;
        const auto h = static_cast<float>(0.15 + lane_height2(lane, pos));
        pos.y = h > 0 ? h : 0;
        at = translation(pos);
        scale(at, {0.3f, 0.3f, 0.3f});
        ModelDraw& mark = add(scene, view.first2 + aim_mark, at, Sort::all);
        mark.colour.a = static_cast<float>(1.0 - 0.05 * i);
    }
}

// a point a step on the ball. decomp2: bowl_trail_reset, bowl_trail_draw
static void step_trail(BowlingView& view, int watched) {
    const World& world = view.now;
    const Ball& ball = world.balls[static_cast<std::size_t>(watched)];
    const Bowler& bowler = world.bowling.bowlers[watched];
    const bool rolling = bowler.state == BowlerState::roll || bowler.state == BowlerState::replay ||
                         bowler.state == BowlerState::result;
    if (view.trail_bowler != watched || !rolling) {
        for (TrailPoint& point : view.trail) {
            point = {ball.pos, 0, 0};
        }
        view.trail_v = 0;
        view.trail_bowler = watched;
        view.trail_tick = world.tick;
        return;
    }
    if (view.trail_tick == world.tick) {
        return;
    }
    view.trail_tick = world.tick;
    const float speed = length(ball.vel);
    view.trail_head = (view.trail_head + 1) % trail_points;
    view.trail_v = static_cast<float>(view.trail_v - 0.1 * speed);
    for (TrailPoint& point : view.trail) {
        point.v = static_cast<float>(point.v + 0.02 * speed);
    }
    TrailPoint& head = view.trail[static_cast<std::size_t>(view.trail_head)];
    head.pos = ball.pos;
    head.alpha = std::clamp(static_cast<float>(10.000000000000002 * speed - 2.0000000000000004), 0.0f, 1.0f);
    head.v = view.trail_v;
}

static void draw_trail(const BowlingView& view, Scene& scene) {
    if (view.trail_quad < 0) {
        return;
    }
    const Vec3 eye = inverse_point(scene.camera, {0, 0, 0});
    const int oldest = (view.trail_head + 1) % trail_points;
    std::array<float, trail_points - 1> alphas = {};
    const int first_bone = static_cast<int>(scene.bones.size());
    for (int i = 0; i < trail_points - 1; ++i) {
        const TrailPoint& point = view.trail[static_cast<std::size_t>((oldest + i) % trail_points)];
        const TrailPoint& next = view.trail[static_cast<std::size_t>((oldest + i + 1) % trail_points)];
        const float t = static_cast<float>(i) / 30.0f;
        const Vec3 to_eye = point.pos - eye;
        const Vec3 dir = point.pos - next.pos;
        Vec3 side = cross(to_eye, dir);
        if (normalize(side) == 0) {
            side = {0, 0, 0};
        }
        side = side * static_cast<float>(0.5 * 0.5 * (1.0 + t));
        const float facing = dot_normalized(to_eye, dir);
        const float across = square_root(std::max(0.0f, 1.0f - facing * facing)); // |sin(acos(x))|
        alphas[static_cast<std::size_t>(i)] = point.alpha * across * sine(to_int(32768.0f * t));
        scene.bones.push_back(translation(point.pos - side));
        scene.bones.push_back(translation(point.pos + side));
    }
    for (int i = 0; i + 1 < trail_points - 1; ++i) {
        const float alpha = (alphas[static_cast<std::size_t>(i)] + alphas[static_cast<std::size_t>(i + 1)]) / 2;
        if (alpha <= 0.004f) {
            continue;
        }
        const TrailPoint& point = view.trail[static_cast<std::size_t>((oldest + i) % trail_points)];
        ModelDraw& draw = add(scene, view.trail_quad, identity(), Sort::all);
        draw.first_bone = first_bone + 2 * i;
        draw.colour.a = alpha;
        draw.fog = false;
        draw.uv_scroll[1] = point.v;
        draw.depth_write = false;
    }
}

void draw_bowling2(BowlingView& view, int watched, ModelId stage_first, bool reflected, Scene& scene) {
    const Bowler& bowler = view.now.bowling.bowlers[watched];
    const LaneShape lane = lane_shape(view.now.bowling, bowler);
    if (!reflected) {
        draw_lane(view, lane, stage_first, scene);
    }
    if (view.first2 >= 0) {
        Mtx door = translation({0, 3.5f, -100.896f});
        rotate_y(door, door_turn(bowler.door_steps));
        add(scene, view.first2 + rocket_door, door, Sort::translucent);
    }
    draw_aim(view, bowler, lane, scene);
    if (reflected) {
        return;
    }
    step_trail(view, watched);
    draw_trail(view, scene);
}
