// The 3D: a frame's scenes turned into the GPU's data and a list of shapes to draw.
#include "math/mtx.hpp"
#include "render/vk_internal.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

static Vec3 normalised(Vec3 v) {
    const float length = std::sqrt(dot(v, v));
    return length > 0 ? v * (1 / length) : v;
}

static void put(float (&out)[4], Vec3 v, float w = 0) {
    out[0] = v.x, out[1] = v.y, out[2] = v.z, out[3] = w;
}

static void put_colour(float (&out)[4], const Colour& colour) {
    out[0] = colour.r, out[1] = colour.g, out[2] = colour.b, out[3] = colour.a;
}

// the rows of the SDK's MTXLookAt from the origin
static void look_at(Vec3 up, Vec3 target, Vec3& right_row, Vec3& up_row, Vec3& look_row) {
    look_row = normalised(-target);
    right_row = normalised(cross(up, look_row));
    up_row = cross(look_row, right_row);
}

static void put_row(float (&out)[4], const Mtx& m, int row) {
    std::copy(m.m[row], m.m[row] + 4, out);
}

// the camera only turns and moves, or mirrors as well
static Mtx camera_to_world(const Mtx& camera) {
    Mtx out{};
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            out.m[row][column] = camera.m[column][row];
            out.m[row][3] -= camera.m[column][row] * camera.m[column][3];
        }
    }
    return out;
}

static void add_surfaces(const Scene& scene, GpuScene& out) {
    const Mtx to_world = camera_to_world(scene.camera);
    const int count = std::min(static_cast<int>(scene.surfaces.size()), max_surfaces);
    for (int i = 0; i < count; ++i) {
        const Surface& surface = scene.surfaces[i];
        GpuSurface& gpu = out.surfaces[i];
        const bool own_uv = surface.kind == SurfaceKind::warp || surface.kind == SurfaceKind::ripple ||
                            surface.kind == SurfaceKind::two_bends || surface.kind == SurfaceKind::whale_pattern ||
                            surface.kind == SurfaceKind::whale_water || surface.kind == SurfaceKind::wavy_mirror ||
                            surface.kind == SurfaceKind::paradise_water || surface.kind == SurfaceKind::boat_water ||
                            surface.kind == SurfaceKind::boat_mirror;
        const Mtx place = own_uv ? surface.place : multiply(surface.place, to_world);
        const Mtx bend = own_uv ? surface.bend_place : multiply(surface.bend_place, to_world);
        for (int row = 0; row < 2; ++row) {
            put_row(gpu.place[row], place, row);
            put_row(gpu.bend_place[row], bend, row);
        }
        put(gpu.light, transform_vector(scene.camera, surface.light), surface.bend);
        for (int row = 0; row < 2; ++row) {
            std::copy(surface.bend_rows[row], surface.bend_rows[row] + 3, gpu.bend_rows[row]);
        }
        for (int layer = 0; layer < 3; ++layer) {
            std::copy(surface.layers[layer], surface.layers[layer] + 4, gpu.layers[layer]);
        }
        if (surface.kind == SurfaceKind::three_waves) { // the third wave's rows, from the world
            Mtx rows = identity();
            std::copy(surface.layers[0], surface.layers[0] + 4, rows.m[0]);
            std::copy(surface.layers[1], surface.layers[1] + 4, rows.m[1]);
            rows = multiply(rows, to_world);
            put_row(gpu.layers[0], rows, 0);
            put_row(gpu.layers[1], rows, 1);
        }
    }
}

static void add_shadows(const Scene& scene, int made_base, GpuScene& out) {
    out.light_count[1] = std::min(static_cast<int>(scene.shadows.size()), max_shadows);
    const Mtx to_world = camera_to_world(scene.camera);
    for (int i = 0; i < out.light_count[1]; ++i) {
        const Shadow& shadow = scene.shadows[i];
        GpuShadow& gpu = out.shadows[i];
        put(gpu.place, transform_point(scene.camera, shadow.pos), shadow.radius);
        put(gpu.way, normalised(transform_vector(scene.camera, shadow.direction)), shadow.reach);
        put_colour(gpu.colour, shadow.colour);
        gpu.colour[3] = -1;
        const int picture = made_picture(0) - shadow.picture;
        if (shadow.picture > made_picture(0) || picture >= static_cast<int>(scene.pictures.size()) ||
            made_base + picture >= max_made_pictures) {
            continue;
        }
        gpu.colour[3] = static_cast<float>(made_base + picture);
        const Mtx place = multiply(shadow.place, to_world);
        for (int row = 0; row < 3; ++row) {
            put_row(gpu.rows[row], place, row);
        }
    }
}

// fov_y as given, so a wide view shows more at the sides
static GpuScene gpu_scene(const Scene& scene, float aspect, int made_base) {
    GpuScene out{};
    const float scale = 1 / std::tan(scene.fov_y * 3.14159265f / 360);
    const float n = scene.near_z, f = scene.far_z;
    out.projection[0] = scale / aspect;
    out.projection[5] = scale;
    out.projection[10] = n / (f - n); // depth 1 at the near end, 0 at the far
    out.projection[11] = -1;
    out.projection[14] = n * f / (f - n);
    out.projection[8] = -scene.shift[0];
    out.projection[9] = scene.shift[1];
    if (scene.ortho[0] != 0 && scene.ortho[1] != 0) {
        out.projection[0] = 1 / scene.ortho[0];
        out.projection[5] = 1 / scene.ortho[1];
        out.projection[10] = 1 / (f - n);
        out.projection[11] = 0;
        out.projection[14] = f / (f - n);
        out.projection[15] = 1;
    }
    put_colour(out.ambient, scene.ambient);
    put_colour(out.fog_colour, scene.fog.colour);
    out.fog[0] = scene.fog.on ? static_cast<float>(scene.fog.kind) : 0;
    out.fog[1] = scene.fog.start;
    out.fog[2] = scene.fog.end;
    out.light_count[0] = std::min(static_cast<int>(scene.lights.size()), max_lights);
    for (int i = 0; i < out.light_count[0]; ++i) {
        const Light& light = scene.lights[i];
        GpuLight& gpu = out.lights[i];
        if (light.point) {
            put(gpu.place, transform_point(scene.camera, light.direction), 1);
        } else {
            const Vec3 shines = normalised(transform_vector(scene.camera, light.direction));
            put(gpu.place, -shines);
        }
        put_colour(gpu.colour, light.colour);
        std::copy(light.falloff, light.falloff + 3, gpu.falloff);
        std::copy(light.spot, light.spot + 3, gpu.spot);
        put(gpu.spot_direction, normalised(transform_vector(scene.camera, light.spot_direction)));
    }
    if (scene.mirrored) {
        const Vec3 normal = transform_vector(scene.camera, scene.plane_normal);
        put(out.plane, normal, -dot(normal, transform_point(scene.camera, scene.plane_pos)));
    }
    add_surfaces(scene, out);
    add_shadows(scene, made_base, out);
    return out;
}

// the light the shiny spot on a ball comes from: the first the draw is lit by, if it is directional
// decomp: load_light_group_uncached
static const GpuLight* shiny_light(const GpuScene& scene, std::uint32_t mask) {
    for (int i = 0; i < scene.light_count[0]; ++i) {
        if (mask & (1u << i)) {
            return scene.lights[i].place[3] == 0 ? &scene.lights[i] : nullptr;
        }
    }
    return nullptr;
}

static GpuDraw gpu_draw(const ModelDraw& draw, const GpuModel& model, const Mtx& to_camera,
                        const GpuScene& scene, int scene_index, int bone_base) {
    GpuDraw out{};
    std::memcpy(out.to_camera, to_camera.m, sizeof out.to_camera);
    put_colour(out.colour, draw.colour);
    put_colour(out.add, draw.add);
    out.uv_scroll[0] = draw.uv_scroll[0];
    out.uv_scroll[1] = draw.uv_scroll[1];
    out.uv_scale_v = draw.uv_scale_v;
    out.scene = scene_index;
    out.first_bone = draw.first_bone >= 0 ? draw.first_bone + bone_base : -1;
    out.light_mask = draw.light_mask;
    if (draw.own_ambient) {
        put_colour(out.ambient, draw.ambient);
        out.ambient[3] = 1;
    }
    out.surface = draw.surface;
    out.shadows = draw.shadows ? static_cast<std::uint32_t>(scene.light_count[1]) : 0;

    // the specular layers look a normal up in their picture as seen along the way to the model
    // decomp: u_compute_post_transform_tex_mtx_0
    Vec3 to_model = transform_point(to_camera, model.centre);
    to_model.z -= model.radius;
    to_model = normalised(to_model);
    Vec3 right, up, look;
    look_at({0, 1, 0}, to_model, right, up, look);
    put(out.view_right, right);
    put(out.view_up, up);

    // and the world ones half way between that and the light
    // decomp: u_compute_post_transform_tex_mtx_1_and_2
    const GpuLight* light = shiny_light(scene, draw.light_mask);
    if (!light) {
        return out;
    }
    const Vec3 to_light = {light->place[0], light->place[1], light->place[2]};
    const Vec3 back = to_model * -0.9f;
    const Vec3 target = (back + to_light) * 0.5f;
    look_at(target - back, target, right, up, look);
    put(out.world_right, right);
    put(out.world_up, up);
    put(out.world_look, look);
    std::copy(light->colour, light->colour + 4, out.world_colour);
    return out;
}

// how far back in the drawing order a shape goes: the originals sort into 0x4000 slots by distance
// decomp: ord_tbl_get_entry_for_pos
static int sort_slot(Vec3 origin_in_camera, float offset) {
    origin_in_camera.z = std::min(origin_in_camera.z, 0.0f);
    const float distance = std::sqrt(dot(origin_in_camera, origin_in_camera)) + offset;
    if (!(distance > 0)) {
        return 0;
    }
    return std::min(static_cast<int>(0x4000 * distance / (distance + 400)), 0x3FFF);
}

// is any of a model on the screen? What bones move may be anywhere
static bool in_view(const GpuScene& scene, const ModelDraw& draw, const GpuModel& model,
                    const Mtx& to_camera) {
    if (draw.first_bone >= 0 || !(model.radius > 0) || scene.projection[11] == 0 || scene.projection[8] != 0 ||
        scene.projection[9] != 0) {
        return true; // an orthographic view is left whole
    }
    float squares = 0;
    for (int column = 0; column < 3; ++column) {
        const Vec3 axis = {to_camera.m[0][column], to_camera.m[1][column], to_camera.m[2][column]};
        squares = std::max(squares, dot(axis, axis));
    }
    const float radius = model.radius * std::sqrt(squares);
    const Vec3 at = transform_point(to_camera, model.centre);
    const float across = scene.projection[0], up = scene.projection[5];
    return at.z < radius && std::abs(at.x) * across + at.z < radius * std::sqrt(across * across + 1) &&
           std::abs(at.y) * up + at.z < radius * std::sqrt(up * up + 1);
}

static constexpr std::uint32_t vertices_per_quad = 6;

// a scene's quads through its projection: two triangles each
static void add_quads(std::span<const Quad> quads, const GpuScene& gpu, int scene_index,
                      std::vector<QuadVertex>& out) {
    const float* p = gpu.projection;
    const int corners[vertices_per_quad] = {0, 1, 2, 0, 2, 3};
    for (const Quad& quad : quads) {
        for (const int corner : corners) {
            QuadVertex& vertex = out.emplace_back();
            const Vec3 at = quad.corners[corner];
            if (quad.whole_view) { // at the far end, where nothing is behind it
                vertex.position[0] = corner == 0 || corner == 3 ? -1.0f : 1.0f;
                vertex.position[1] = corner < 2 ? 1.0f : -1.0f;
                vertex.position[2] = 0;
                vertex.position[3] = 1;
            } else {
                vertex.position[0] = at.x * p[0] + at.z * p[8];
                vertex.position[1] = at.y * p[5] + at.z * p[9];
                vertex.position[2] = at.z * p[10] + p[14];
                vertex.position[3] = -at.z;
            }
            vertex.uv[0] = quad.uv[corner][0];
            vertex.uv[1] = quad.uv[corner][1];
            const float alpha = quad.corner_alpha[corner];
            const float* rgb = quad.corner_rgb[corner];
            put_colour(vertex.colour, {quad.colour.r * rgb[0] * alpha, quad.colour.g * rgb[1] * alpha,
                                       quad.colour.b * rgb[2] * alpha, quad.colour.a * alpha});
            vertex.bend_uv[0] = quad.bend_uv[corner][0];
            vertex.bend_uv[1] = quad.bend_uv[corner][1];
            vertex.bend_uv[2] = quad.mask_red ? 1.0f : 0.0f;
            std::copy(quad.bend_rows[0], quad.bend_rows[0] + 3, vertex.bend_row0);
            std::copy(quad.bend_rows[1], quad.bend_rows[1] + 3, vertex.bend_row1);
            vertex.bend_row0[3] = quad.grey ? (quad.grey_adds ? -4.0f : -3.0f) : quad.depth_fade ? -2.0f : quad.fog && !quad.whole_view ? -at.z : -1.0f;
            vertex.bend_row1[3] = static_cast<float>(scene_index);
        }
    }
}

// a little square round each probe, 3 pixels across, at its depth; nothing is added to the colour
static void add_probes(VulkanState& vk, const Scene& scene, const GpuScene& gpu, int scene_index, float width,
                       float height) {
    const float* p = gpu.projection;
    for (const DepthProbe& probe : scene.probes) {
        const Vec3 at = probe.at;
        if (vk.probe_count >= max_probes || at.z >= -scene.near_z || width <= 0 || height <= 0) {
            continue;
        }
        const float dx = 3.0f / width * -at.z / std::abs(p[0]);
        const float dy = 3.0f / height * -at.z / std::abs(p[5]);
        const Vec3 corners[4] = {{at.x - dx, at.y + dy, at.z}, {at.x + dx, at.y + dy, at.z},
                                 {at.x + dx, at.y - dy, at.z}, {at.x - dx, at.y - dy, at.z}};
        vk.probe_keys[vk.probe_count] = probe.key;
        vk.probe_vertices[vk.probe_count] = static_cast<std::uint32_t>(vk.quad_vertices.size());
        vk.probe_count += 1;
        for (const int corner : {0, 1, 2, 0, 2, 3}) {
            QuadVertex& vertex = vk.quad_vertices.emplace_back();
            const Vec3 c = corners[corner];
            vertex = {};
            vertex.position[0] = c.x * p[0];
            vertex.position[1] = c.y * p[5];
            vertex.position[2] = c.z * p[10] + p[14];
            vertex.position[3] = -c.z;
            vertex.bend_row0[3] = -1;
            vertex.bend_row1[3] = static_cast<float>(scene_index);
        }
    }
}

// does it show the screen copy?
static bool shows_copy(const ModelDraw& draw, const Scene& scene) {
    if (draw.surface < 0 || draw.surface >= std::min(static_cast<int>(scene.surfaces.size()), max_surfaces)) {
        return false;
    }
    const TextureId(&pictures)[3] = scene.surfaces[draw.surface].pictures;
    return std::find(std::begin(pictures), std::end(pictures), screen_copy) != std::end(pictures);
}

bool vk_prepare_scenes(VulkanState& vk, const Frame& frame, SceneList& list,
                       std::vector<std::vector<ShapeDraw>>& scene_shapes) {
    struct Later {
        int slot;
        ShapeDraw shape;
    };
    std::vector<GpuScene> scenes;
    std::vector<GpuDraw> draws;
    std::vector<Mtx> bones;
    scene_shapes.clear();
    vk.quad_vertices.clear();
    vk.scene_quads.clear();
    vk.scene_copied.clear();
    vk.scene_probes.clear();
    vk.probe_count = 0;
    list.scenes.clear();
    list.made_base.clear();

    // every scene's own pictures first, each in the next slot
    int slots = 0;
    std::vector<int> owner_base;
    std::vector<float> owner_aspect; // each made picture's owner's shape
    for (const std::vector<Scene>* group : {&frame.reflections, &frame.scenes}) {
        for (const Scene& scene : *group) {
            owner_base.push_back(slots);
            for (const Scene& picture : scene.pictures) {
                if (slots >= max_made_pictures || !vk_fit_made(vk, slots, picture.size[0], picture.size[1])) {
                    break;
                }
                list.scenes.push_back(&picture);
                list.made_base.push_back(max_made_pictures); // no pictures of its own
                owner_aspect.push_back(scene.rect[2] * static_cast<float>(vk.output.width) /
                                       std::max(scene.rect[3] * static_cast<float>(vk.output.height), 1.0f));
                slots += 1;
            }
        }
    }
    list.pictures = list.scenes.size();
    list.reflections = frame.reflections.size();
    std::size_t owner = 0;
    for (const std::vector<Scene>* group : {&frame.reflections, &frame.scenes}) {
        for (const Scene& scene : *group) {
            list.scenes.push_back(&scene);
            list.made_base.push_back(owner_base[owner++]);
        }
    }

    for (std::size_t index = 0; index < list.scenes.size(); ++index) {
        const Scene& scene = *list.scenes[index];
        const int made_base = list.made_base[index];
        // what the mirrors show is drawn at half size (not all of it is mirrored: Story's board copies
        // the frame so); a made picture at its own
        const bool made = index < list.pictures;
        const GpuImage& target = made ? vk.made[index]
                                 : index < list.pictures + list.reflections ? vk.mirror : vk.scene;
        const float width = made ? static_cast<float>(target.width) : scene.rect[2] * static_cast<float>(vk.output.width);
        const float height = made ? static_cast<float>(target.height) : scene.rect[3] * static_cast<float>(vk.output.height);
        const int bone_base = static_cast<int>(bones.size());
        bones.insert(bones.end(), scene.bones.begin(), scene.bones.end());
        const float own_aspect = height > 0 ? width / height : 1;
        const float aspect = !made || scene.aspect == 0 ? own_aspect
                             : scene.aspect < 0         ? owner_aspect[index]
                                                        : scene.aspect;
        scenes.push_back(gpu_scene(scene, aspect, made_base));
        scenes.back().screen[0] = static_cast<float>(target.width);
        scenes.back().screen[1] = static_cast<float>(target.height);
        vk.scene_quads.push_back(static_cast<std::uint32_t>(vk.quad_vertices.size()));
        add_quads(scene.quads, scenes.back(), static_cast<int>(scenes.size()) - 1, vk.quad_vertices);
        add_quads(scene.depth_masks, scenes.back(), static_cast<int>(scenes.size()) - 1, vk.quad_vertices);
        vk.scene_probes.push_back(static_cast<std::uint32_t>(vk.probe_count));
        if (index >= list.pictures + list.reflections) {
            add_probes(vk, scene, scenes.back(), static_cast<int>(scenes.size()) - 1, width, height);
        }

        // the shapes to draw now, and the ones to sort
        std::vector<ShapeDraw> shapes;
        std::vector<Later> later;
        for (const ModelDraw& draw : scene.models) {
            if (draw.model < 0 || draw.model >= static_cast<int>(vk.models.size()) ||
                vk.models[draw.model].set < 0) {
                continue;
            }
            const GpuModel& model = vk.models[draw.model];
            const Mtx to_camera = multiply(scene.camera, draw.transform);
            if (!in_view(scenes.back(), draw, model, to_camera)) {
                continue;
            }
            const auto index = static_cast<std::uint32_t>(draws.size());
            draws.push_back(gpu_draw(draw, model, to_camera, scenes.back(),
                                     static_cast<int>(scenes.size()) - 1, bone_base));
            if (draw.sort_whole) {
                // backwards: the list is turned round below. Sort::translucent draws its opaque now
                const int slot = sort_slot(transform_point(to_camera, model.centre), draw.sort_offset);
                for (auto shape = model.shapes.rbegin(); shape != model.shapes.rend(); ++shape) {
                    if (draw.sort == Sort::translucent && !shape->translucent) {
                        continue;
                    }
                    later.push_back({slot, {index, &draw, &model, &*shape, &scene, made_base}});
                }
                for (const ModelShape& shape : model.shapes) {
                    if (draw.sort == Sort::translucent && !shape.translucent) {
                        shapes.push_back({index, &draw, &model, &shape, &scene, made_base});
                    }
                }
                continue;
            }
            for (const ModelShape& shape : model.shapes) {
                const ShapeDraw one = {index, &draw, &model, &shape, &scene, made_base};
                if (draw.sort == Sort::all ||
                    (draw.sort == Sort::translucent && shape.translucent)) {
                    later.push_back(
                        {sort_slot(transform_point(to_camera, shape.origin), draw.sort_offset),
                         one});
                } else {
                    shapes.push_back(one);
                }
            }
        }

        // far to near; in one slot the last put in goes first, as the originals' lists did
        std::reverse(later.begin(), later.end());
        std::stable_sort(later.begin(), later.end(),
                         [](const Later& a, const Later& b) { return a.slot > b.slot; });
        for (const Later& one : later) {
            shapes.push_back(one.shape);
        }
        // what shows the screen copy last, in its order; only a window's scene has one
        const auto copied = std::stable_partition(shapes.begin(), shapes.end(), [](const ShapeDraw& one) {
            return !shows_copy(*one.draw, *one.scene);
        });
        if (index < list.pictures + list.reflections) {
            shapes.erase(copied, shapes.end());
        }
        list.copies = list.copies || copied != shapes.end();
        if (index >= list.pictures + list.reflections) {
            for (const Quad& quad : scene.quads) {
                list.whole = list.whole || quad.texture == screen_whole;
            }
            list.keep_whole = list.keep_whole || scene.keep_whole;
        }
        list.copies = list.copies || list.whole;
        vk.scene_copied.push_back(static_cast<std::uint32_t>(copied - shapes.begin()));
        scene_shapes.push_back(shapes);
    }

    vk.scene_probes.push_back(static_cast<std::uint32_t>(vk.probe_count));
    const VkBufferUsageFlags storage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    if (!vk_fill_buffer(vk, scenes.data(), scenes.size() * sizeof(GpuScene), storage, vk.scenes) ||
        !vk_fill_buffer(vk, draws.data(), draws.size() * sizeof(GpuDraw), storage, vk.draws) ||
        !vk_fill_buffer(vk, bones.data(), bones.size() * sizeof(Mtx), storage, vk.bones) ||
        !vk_fill_buffer(vk, vk.quad_vertices.data(), vk.quad_vertices.size() * sizeof(QuadVertex),
                        VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, vk.quads)) {
        return false;
    }
    vk_write_frame_set(vk);
    return true;
}

static std::uint32_t pack(const std::uint8_t (&rgb)[4], std::uint8_t alpha) {
    return static_cast<std::uint32_t>(rgb[0]) | static_cast<std::uint32_t>(rgb[1]) << 8 |
           static_cast<std::uint32_t>(rgb[2]) << 16 | static_cast<std::uint32_t>(alpha) << 24;
}

static const Surface* surface_of(const ShapeDraw& one) {
    const int index = one.draw->surface;
    const std::vector<Surface>& surfaces = one.scene->surfaces;
    return index >= 0 && index < std::min(static_cast<int>(surfaces.size()), max_surfaces)
               ? &surfaces[index]
               : nullptr;
}

// decomp: build_tev_material
static ShapeConstants shape_constants(const ShapeDraw& one) {
    const ModelShape& shape = *one.shape;
    const std::uint8_t white[4] = {255, 255, 255, 255};
    const float alpha = std::clamp(shape.alpha, 0.0f, 1.0f) * 255 + 0.5f;
    ShapeConstants out{};
    out.draw = one.index;
    out.flags = (shape.lit ? shape_lit : 0) | (shape.vertex_colours ? shape_vertex_colours : 0) |
                (shape.fog && one.draw->fog ? shape_fog : 0);
    out.material =
        pack(shape.own_colours ? shape.material : white, static_cast<std::uint8_t>(alpha));
    out.ambient = pack(shape.own_colours ? shape.ambient : white, 255);
    out.layer_count = static_cast<std::uint32_t>(shape.layer_count);
    for (int i = 0; i < shape.layer_count; ++i) {
        const ModelLayer& layer = shape.layers[i];
        out.layers[i] = static_cast<std::uint32_t>(layer.kind) |
                        static_cast<std::uint32_t>(layer.colour) << 4 |
                        static_cast<std::uint32_t>(layer.alpha) << 8 |
                        static_cast<std::uint32_t>(layer.channel) << 12 |
                        static_cast<std::uint32_t>(layer.scrolls) << 16;
        out.tints[i] = pack(layer.tint, 255);
    }
    if (const Surface* surface = surface_of(one)) {
        SurfaceKind kind = surface->kind;
        if (kind == SurfaceKind::ball_shell) { // decomp2: ball_envmap_func's switch on the part
            const bool shell = shape.part == 0 || shape.part == 1, shine = shape.part == 4 || shape.part == 5;
            kind = shine ? SurfaceKind::ball_shine : kind;
            out.surface = shell || shine ? static_cast<std::uint32_t>(kind) + 1 : 0;
            return out;
        }
        out.surface = static_cast<std::uint32_t>(kind) + 1;
    }
    return out;
}

// what is bound already, so a run of shapes alike binds it once
struct ShapeBinds {
    VkPipeline pipeline = VK_NULL_HANDLE;
    VkDescriptorSet pictures = VK_NULL_HANDLE;
};

static void record_shape(VulkanState& vk, const ShapeDraw& one, ShapeBinds& bound) {
    const ModelShape& shape = *one.shape;
    TextureId textures[pictures_in_set] = {vk.white, vk.white, vk.white, vk.white, vk.white, vk.white};
    SamplerKey samplers[pictures_in_set];
    for (int i = 0; i < shape.layer_count; ++i) {
        const ModelLayer& layer = shape.layers[i];
        textures[i] = layer.texture;
        samplers[i] = {layer.wrap_u, layer.wrap_v, layer.nearest, layer.mips, layer.lod_bias};
    }
    if (const Surface* surface = surface_of(one)) {
        for (int i = 0; i < 3; ++i) {
            const TextureId picture = surface->pictures[i];
            const int made = one.made_base + made_picture(0) - picture;
            textures[3 + i] = picture >= 0 || picture == screen_copy ? picture
                              : picture <= made_picture(0) && made < max_made_pictures &&
                                        made_picture(0) - picture < static_cast<int>(one.scene->pictures.size())
                                  ? made_slot(made)
                                  : vk.white;
        }
        if (surface->kind == SurfaceKind::caustics) {
            samplers[4].u = samplers[4].v = Wrap::clamp;
        }
        if (surface->kind == SurfaceKind::sea_caustics || surface->kind == SurfaceKind::sea_light) {
            samplers[5].u = samplers[5].v = Wrap::clamp;
        }
        if (surface->kind == SurfaceKind::whale_pattern || surface->kind == SurfaceKind::whale_water) {
            samplers[3].u = samplers[3].v = Wrap::clamp;
        }
        if (surface->kind == SurfaceKind::gear_river) { // decomp2: gear_mirror_render, gear_model_find_proc
            samplers[3].u = samplers[3].v = samplers[4].u = samplers[4].v = Wrap::mirror;
            samplers[4].mips = false; // GX_FALSE: the noise's first level only, as near as far
        }
        if (surface->kind == SurfaceKind::colony_shadow || surface->kind == SurfaceKind::dome_light) {
            samplers[3].u = samplers[3].v = Wrap::clamp; // decomp2: spa2_render_shadow's GX_CLAMP
        }
        if (surface->kind == SurfaceKind::bubble) { // decomp2: bubble_bubbles_deferred_draw's GX_CLAMP
            samplers[3].u = samplers[3].v = Wrap::clamp;
        }
        if (surface->kind == SurfaceKind::pilot_sea) { // decomp: make_pilot_sea_ripple_texture's GX_MIRROR
            samplers[3].u = samplers[3].v = Wrap::mirror;
            samplers[4].u = samplers[4].v = Wrap::clamp;
        }
        if (surface->kind == SurfaceKind::refract) { // decomp2: fn_1_8CCC's GX_CLAMP, fn_1_8B44's GX_MIRROR
            samplers[3].u = samplers[3].v = Wrap::clamp;
            samplers[4].u = samplers[4].v = Wrap::mirror;
        }
        if (surface->kind == SurfaceKind::spa) { // decomp2: bubble_draw_spa's, bubble_make_ripple_tex's GX_CLAMP
            samplers[3].u = samplers[3].v = samplers[4].u = samplers[4].v = Wrap::clamp;
        }
        if (surface->kind == SurfaceKind::wormhole) { // decomp2: fn_1_E03FC's GX_CLAMP, fn_1_E0B10's GX_MIRROR
            samplers[3].u = samplers[3].v = Wrap::clamp;
            samplers[4].u = samplers[4].v = samplers[5].u = samplers[5].v = Wrap::mirror;
        }
        if (surface->kind == SurfaceKind::flat_mirror) { // decomp2: rend_efc_flat_mirror_init's GX_CLAMP
            samplers[3].u = samplers[3].v = Wrap::clamp;
        }
        if (surface->kind == SurfaceKind::whale_water) { // decomp2: whale_make_refl_tex's GX_MIRROR
            samplers[4].u = samplers[4].v = Wrap::mirror;
        }
    }
    const VkDescriptorSet set = vk_texture_set(vk, textures, samplers);
    const VkPipeline pipeline = vk_model_pipeline(vk, vk_shape_key(shape, *one.draw, one.scene->mirrored));
    if (!set || !pipeline || shape.index_count == 0) {
        return;
    }
    const ShapeConstants constants = shape_constants(one);
    if (pipeline != bound.pipeline) {
        vkCmdBindPipeline(vk.command, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        bound.pipeline = pipeline;
    }
    if (set != bound.pictures) {
        vkCmdBindDescriptorSets(vk.command, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.pipeline_layout, 1, 1,
                                &set, 0, nullptr);
        bound.pictures = set;
    }
    vkCmdPushConstants(vk.command, vk.pipeline_layout,
                       VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                       sizeof constants, &constants);
    vkCmdDrawIndexed(vk.command, shape.index_count, 1, shape.first_index, one.model->first_vertex,
                     0);
}

// after its models, in runs that look the same
// those that show screen_whole only in part 2, after the copy; the others before it
static void record_quads(VulkanState& vk, const Scene& scene, std::uint32_t first_vertex, int part) {
    if (scene.quads.empty()) {
        return;
    }
    const VkDeviceSize zero = 0;
    vkCmdBindVertexBuffers(vk.command, 0, 1, &vk.quads.buffer, &zero);
    std::size_t first = 0;
    while (first < scene.quads.size()) {
        const Quad& quad = scene.quads[first];
        std::size_t last = first + 1;
        while (last < scene.quads.size() && scene.quads[last].texture == quad.texture && scene.quads[last].mask == quad.mask &&
               scene.quads[last].bend == quad.bend &&
               scene.quads[last].blend == quad.blend && scene.quads[last].depth_test == quad.depth_test &&
               scene.quads[last].repeat_u == quad.repeat_u && scene.quads[last].repeat_v == quad.repeat_v) {
            last += 1;
        }
        if (part != 0 && (quad.texture == screen_whole) != (part == 2)) {
            first = last;
            continue;
        }
        const SamplerKey key = {quad.repeat_u ? Wrap::repeat : Wrap::clamp,
                                quad.repeat_v ? Wrap::repeat : Wrap::clamp, false, false, 0};
        const SamplerKey clamped = {Wrap::clamp, Wrap::clamp, false, false, 0};
        const SamplerKey samplers[pictures_in_set] = {quad.texture == screen_whole ? clamped : key, key, key,
                                                      {Wrap::clamp, Wrap::clamp, true, false, 0}, key};
        const TextureId shown = quad.texture >= 0 || quad.texture == screen_whole ? quad.texture : vk.white;
        const TextureId textures[pictures_in_set] = {shown,
                                                     quad.mask >= 0 ? quad.mask : vk.white,
                                                     quad.bend >= 0 ? quad.bend : vk.white,
                                                     vk.one_sample ? vk.white : screen_depth, vk.white, vk.white};
        const VkDescriptorSet set = vk_texture_set(vk, textures, samplers);
        const VkPipeline pipeline = vk_quad_pipeline(vk, quad.blend, quad.depth_test);
        if (set && pipeline) {
            vkCmdBindPipeline(vk.command, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
            vkCmdBindDescriptorSets(vk.command, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.pipeline_layout, 1, 1,
                                    &set, 0, nullptr);
            vkCmdDraw(vk.command, static_cast<std::uint32_t>(last - first) * vertices_per_quad, 1,
                      first_vertex + static_cast<std::uint32_t>(first) * vertices_per_quad, 0);
        }
        first = last;
    }
}

// into the depth alone, after the clear and before its models; they come after its quads
static void record_depth_masks(VulkanState& vk, const Scene& scene, std::uint32_t first_vertex) {
    if (scene.depth_masks.empty()) {
        return;
    }
    const SamplerKey key = {Wrap::clamp, Wrap::clamp, false, false, 0};
    const SamplerKey samplers[pictures_in_set] = {key, key, key, key, key};
    const TextureId textures[pictures_in_set] = {vk.white, vk.white, vk.white, vk.white, vk.white, vk.white};
    const VkDescriptorSet set = vk_texture_set(vk, textures, samplers);
    const VkPipeline pipeline = vk_mask_pipeline(vk);
    if (!set || !pipeline) {
        return;
    }
    const VkDeviceSize zero = 0;
    vkCmdBindVertexBuffers(vk.command, 0, 1, &vk.quads.buffer, &zero);
    vkCmdBindPipeline(vk.command, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    vkCmdBindDescriptorSets(vk.command, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.pipeline_layout, 1, 1, &set, 0,
                            nullptr);
    vkCmdDraw(vk.command, static_cast<std::uint32_t>(scene.depth_masks.size()) * vertices_per_quad, 1,
              first_vertex + static_cast<std::uint32_t>(scene.quads.size()) * vertices_per_quad, 0);
}

// each an occlusion query round its square, after everything else the scene draws
static void record_probes(VulkanState& vk, std::size_t scene) {
    const std::uint32_t first = vk.scene_probes[scene], end = vk.scene_probes[scene + 1];
    if (first == end) {
        return;
    }
    const SamplerKey key = {Wrap::clamp, Wrap::clamp, false, false, 0};
    const SamplerKey samplers[pictures_in_set] = {key, key, key, key, key};
    const TextureId textures[pictures_in_set] = {vk.white, vk.white, vk.white, vk.white, vk.white, vk.white};
    const VkDescriptorSet set = vk_texture_set(vk, textures, samplers);
    const VkPipeline pipeline = vk_quad_pipeline(vk, SpriteBlend::add, true);
    if (!set || !pipeline) {
        return;
    }
    const VkDeviceSize zero = 0;
    vkCmdBindVertexBuffers(vk.command, 0, 1, &vk.quads.buffer, &zero);
    vkCmdBindPipeline(vk.command, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    vkCmdBindDescriptorSets(vk.command, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.pipeline_layout, 1, 1, &set, 0,
                            nullptr);
    for (std::uint32_t q = first; q < end; ++q) {
        vkCmdBeginQuery(vk.command, vk.probes, q, 0);
        vkCmdDraw(vk.command, vertices_per_quad, 1, vk.probe_vertices[q], 0);
        vkCmdEndQuery(vk.command, vk.probes, q);
    }
}

void vk_record_scenes(VulkanState& vk, std::span<const Scene* const> scenes, const GpuImage& target,
                      std::span<const std::vector<ShapeDraw>> scene_shapes, std::size_t first, int part) {
    vkCmdBindDescriptorSets(vk.command, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.pipeline_layout, 0, 1,
                            &target == &vk.scene ? &vk.frame_set : &vk.mirror_set, 0, nullptr);
    for (std::size_t i = 0; i < scenes.size(); ++i) {
        const Scene& scene = *scenes[i];
        if (scene.after_copy && part == 1) {
            continue; // all of it after the copies
        }
        const int own = scene.after_copy ? 0 : part;

        // its part of the window, whole pixels; a made picture is all of its own
        const float whole[4] = {0, 0, 1, 1};
        const float* rect = &target == &vk.scene || &target == &vk.mirror ? scene.rect : whole;
        const float w = static_cast<float>(target.width), h = static_cast<float>(target.height);
        const int x0 = std::clamp(static_cast<int>(std::lround(rect[0] * w)), 0, target.width);
        const int y0 = std::clamp(static_cast<int>(std::lround(rect[1] * h)), 0, target.height);
        const int x1 =
            std::clamp(static_cast<int>(std::lround((rect[0] + rect[2]) * w)), x0, target.width);
        const int y1 =
            std::clamp(static_cast<int>(std::lround((rect[1] + rect[3]) * h)), y0, target.height);
        if (x1 == x0 || y1 == y0) {
            continue;
        }
        const VkRect2D area{
            {x0, y0}, {static_cast<std::uint32_t>(x1 - x0), static_cast<std::uint32_t>(y1 - y0)}};
        // a negative height turns Vulkan's screen the right way up
        const VkViewport viewport{static_cast<float>(x0),
                                  static_cast<float>(y1),
                                  static_cast<float>(x1 - x0),
                                  static_cast<float>(y0 - y1),
                                  0,
                                  1};
        vkCmdSetViewport(vk.command, 0, 1, &viewport);
        vkCmdSetScissor(vk.command, 0, 1, &area);

        // clear it
        VkClearAttachment clears[2]{};
        clears[0].aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
        clears[1].aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        const Colour& colour = scene.clear_colour;
        clears[1].clearValue.color = {{colour.r, colour.g, colour.b, 1}};
        const VkClearRect clear_rect{area, 0, 1};
        if (own != 2) {
            vkCmdClearAttachments(vk.command, scene.clear ? 2 : 1, clears, 1, &clear_rect);
            record_depth_masks(vk, scene, vk.scene_quads[first + i]);
        }

        // draw its shapes
        int bound_set = -1;
        ShapeBinds bound;
        const std::vector<ShapeDraw>& shapes = scene_shapes[i];
        const std::size_t copied = std::min<std::size_t>(vk.scene_copied[first + i], shapes.size());
        const std::size_t from = own == 2 ? copied : 0, to = own == 1 ? copied : shapes.size();
        for (std::size_t s = from; s < to; ++s) {
            const ShapeDraw& one = shapes[s];
            if (one.model->set != bound_set) {
                bound_set = one.model->set;
                const GpuModelSet& set = vk.sets[bound_set];
                const VkDeviceSize zero = 0;
                vkCmdBindVertexBuffers(vk.command, 0, 1, &set.vertices.buffer, &zero);
                vkCmdBindIndexBuffer(vk.command, set.indices.buffer, 0, VK_INDEX_TYPE_UINT32);
            }
            record_shape(vk, one, bound);
        }
        record_quads(vk, scene, vk.scene_quads[first + i], own);
        if (own != 1) {
            record_probes(vk, first + i);
        }
    }
}
