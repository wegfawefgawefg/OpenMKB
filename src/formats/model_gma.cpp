// GMA files: the models of both games. The structures are in the SMB1 decomp/src/avdisp.h, how they draw
// in avdisp.c, and what game 2 adds in the SMB2 decomp/src/avtev.c.
#include "disc/big_endian.hpp"
#include "formats/model.hpp"

#include <algorithm>
#include <cmath>

using File = std::span<const std::uint8_t>;

static constexpr std::uint32_t no_model = 0xFFFFFFFF;

// model flags
static constexpr std::uint32_t model_16_bit = 0x01;
static constexpr std::uint32_t model_stitched = 0x04;  // one bone a vertex
static constexpr std::uint32_t model_skinned = 0x08;   // several bones a vertex
static constexpr std::uint32_t model_effective = 0x10; // reshaped by the program

// shape flags
static constexpr std::uint32_t shape_unlit = 0x01;
static constexpr std::uint32_t shape_double_sided = 0x02;
static constexpr std::uint32_t shape_no_fog = 0x04;
static constexpr std::uint32_t shape_own_colours = 0x08;
static constexpr std::uint32_t shape_own_src = 0x20;
static constexpr std::uint32_t shape_own_dst = 0x40;
static constexpr std::uint32_t shape_simple = 0x80;

// layer flags
static constexpr std::uint32_t layer_view_specular = 0x1;
static constexpr std::uint32_t layer_bump = 0x2;
static constexpr std::uint32_t layer_nearest = 0x800;
static constexpr std::uint32_t layer_alpha = 0x2000;
static constexpr std::uint32_t layer_world_specular = 0x8000;
static constexpr std::uint32_t layer_scrolls = 0x20000;       // game 2
static constexpr std::uint32_t layer_has_strength = 0x100000; // game 2

// a shape's vertex attributes, a bit each in GX's numbering
static constexpr std::uint32_t has_bone = 1 << 0;
static constexpr std::uint32_t has_position = 1 << 9;
static constexpr std::uint32_t has_normal = 1 << 10;
static constexpr std::uint32_t has_colour = 1 << 11;
static constexpr std::uint32_t has_uv0 = 1 << 13;
static constexpr std::uint32_t known_attributes =
    has_bone | has_position | has_normal | has_colour | has_uv0 | has_uv0 << 1 | has_uv0 << 2;

static constexpr std::size_t model_header_size = 0x40;
static constexpr std::size_t layer_size = 0x20;
static constexpr std::size_t matrix_size = 0x30;
static constexpr std::size_t shape_size = 0x60;
static constexpr std::size_t extra_lists_size = 0x20;
static constexpr std::size_t vertex_info_size = 0x20;
static constexpr std::size_t influence_size = 0x20;

static constexpr int draw_strip = 0x98; // the only command in any list, plus the vertex format

static float fixed_point(File file, std::size_t at, float one) {
    return static_cast<float>(static_cast<std::int16_t>(be16(file, at))) / one;
}

// three numbers, as floats or as 16-bit fractions of `one`
static Vec3 read_vec3(File file, std::size_t at, bool small, float one) {
    if (small) {
        return {fixed_point(file, at, one), fixed_point(file, at + 2, one),
                fixed_point(file, at + 4, one)};
    }
    return {be_float(file, at), be_float(file, at + 4), be_float(file, at + 8)};
}

static void read_uv(File file, std::size_t at, bool small, float uv[2]) {
    uv[0] = small ? fixed_point(file, at, 8192) : be_float(file, at);
    uv[1] = small ? fixed_point(file, at + 2, 8192) : be_float(file, at + 4);
}

static void read_colour(File file, std::size_t at, std::uint8_t colour[4]) {
    for (int i = 0; i < 4; ++i) {
        colour[i] = be8(file, at + i);
    }
}

// A skinned model's come in any length. A few on the discs are not numbers; up does for those.
static Vec3 read_normal(File file, std::size_t at, bool small) {
    const Vec3 n = read_vec3(file, at, small, 16384);
    const float length = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
    if (!(length > 0)) {
        return {0, 1, 0};
    }
    return {n.x / length, n.y / length, n.z / length};
}

static ModelVertex blank_vertex() {
    ModelVertex vertex = {};
    std::fill_n(vertex.colour, 4, std::uint8_t{255});
    return vertex;
}

// `corners` are a strip's vertices in turn. Every other triangle of a strip goes the other way
// round; `flip` turns them all round.
static void add_strip(Model& model, std::span<const std::uint32_t> corners, bool flip) {
    for (std::size_t i = 2; i < corners.size(); ++i) {
        const bool reversed = (i % 2 == 1) != flip;
        model.indices.push_back(corners[i - 2]);
        model.indices.push_back(corners[reversed ? i : i - 1]);
        model.indices.push_back(corners[reversed ? i - 1 : i]);
    }
}

// A display list. `slots` are the bones in GX's matrix slots 1 to 8.
static bool read_display_list(File file, std::size_t at, std::size_t size, std::uint32_t attributes,
                              const std::uint8_t slots[8], bool flip, Model& model) {
    if (at > file.size() || size > file.size() - at || (attributes & ~known_attributes)) {
        return false;
    }
    const std::size_t end = at + size;
    std::vector<std::uint32_t> corners;
    while (at < end) {
        const int command = file[at++];
        if (command == 0) {
            continue; // padding
        }
        const bool small = command == draw_strip + 1;
        if (command != draw_strip && !small) {
            return false;
        }
        const int count = be16(file, at);
        at += 2;
        corners.clear();
        for (int i = 0; i < count && at < end; ++i) {
            ModelVertex vertex = blank_vertex();
            if (attributes & has_bone) {
                const int slot = file[at++] / 3;
                if (slot >= 1 && slot <= 8 && slots[slot - 1] != 0xFF) {
                    vertex.bones[0] = slots[slot - 1];
                    vertex.weights[0] = 1;
                }
            }
            vertex.position = read_vec3(file, at, small, 8192);
            at += small ? 6 : 12;
            if (attributes & has_normal) {
                vertex.normal = read_normal(file, at, small);
                at += small ? 6 : 12;
            }
            if (attributes & has_colour) {
                read_colour(file, at, vertex.colour);
                at += 4;
            }
            for (int uv = 0; uv < 3; ++uv) {
                if (attributes & has_uv0 << uv) {
                    read_uv(file, at, small, vertex.uv[uv]);
                    at += small ? 4 : 8;
                }
            }
            corners.push_back(static_cast<std::uint32_t>(model.vertices.size()));
            model.vertices.push_back(vertex);
        }
        add_strip(model, corners, flip);
    }
    return true;
}

static void set_slots(File file, std::size_t at, std::uint8_t slots[8]) {
    for (int i = 0; i < 8; ++i) {
        if (be8(file, at + i) != 0xFF) {
            slots[i] = be8(file, at + i);
        }
    }
}

// A shape's display lists, up to four: the outside, the inside, then the same again with other
// bones in the slots. An inside list is the other way round, so it is turned to match. `at` comes
// out at the next shape.
static bool read_shape_lists(File file, std::size_t& at, std::uint8_t slots[8], Model& model) {
    const std::size_t shape = at;
    const int present = be8(file, shape + 0x13);
    const std::uint32_t attributes = be32(file, shape + 0x1C);
    set_slots(file, shape + 0x20, slots);
    at += shape_size;
    for (int i = 0; i < 2; ++i) {
        if (present & 1 << i) {
            const std::size_t size = be32(file, shape + 0x28 + i * 4);
            if (!read_display_list(file, at, size, attributes, slots, i == 1, model)) {
                return false;
            }
            at += size;
        }
    }
    if (present & 0xC) {
        const std::size_t extra = at;
        set_slots(file, extra, slots);
        at += extra_lists_size;
        for (int i = 0; i < 2; ++i) {
            const std::size_t size = be32(file, extra + 8 + i * 4);
            if (!read_display_list(file, at, size, attributes, slots, i == 1, model)) {
                return false;
            }
            at += size;
        }
    }
    return true;
}

// The vertices of a skinned or effective model: one list that every shape's strips index. `info` is
// where the model's shapes would be, and says where everything is. One model is `small`, 16-bit.
static bool read_vertex_list(File file, std::size_t info, bool small, Model& model) {
    const std::size_t count = be32(file, info);
    const std::size_t start = info + be32(file, info + 8);
    const std::size_t size = small ? 0x20 : 0x40;
    if (start > file.size() || count > (file.size() - start) / size) {
        return false;
    }
    for (std::size_t i = 0; i < count; ++i) {
        const std::size_t at = start + i * size;
        ModelVertex vertex = blank_vertex();
        vertex.position = read_vec3(file, at, small, 8192);
        vertex.normal = read_normal(file, at + (small ? 0x6 : 0xC), small);
        read_colour(file, at + (small ? 0x18 : 0x30), vertex.colour);
        for (int uv = 0; uv < 3; ++uv) {
            read_uv(file, at + (small ? 0xC + uv * 4 : 0x18 + uv * 8), small, vertex.uv[uv]);
        }
        model.vertices.push_back(vertex);
    }
    return true;
}

// Which bones pull each vertex of a skinned model: its count is in the vertex, and all the
// vertices' follow one another in their own list. The four strongest are kept (12 vertices have
// five). decomp2: g_avdisp_smth_with_transforms
static bool read_influences(File file, std::size_t info, Model& model) {
    std::size_t at = info + be32(file, info + 4);
    const std::size_t vertices = info + be32(file, info + 8);
    for (std::size_t i = 0; i < model.vertices.size(); ++i) {
        ModelVertex& vertex = model.vertices[i];
        const int count = be8(file, vertices + i * 0x40 + 0x34);
        for (int j = 0; j < count; ++j) {
            const int bone = be16(file, at + 0x18);
            const float weight = be_float(file, at + 0x1C);
            at += influence_size;
            if (bone >= model.bone_count) {
                return false;
            }
            float* weakest = std::min_element(vertex.weights, vertex.weights + 4);
            if (weight > *weakest) {
                *weakest = weight;
                vertex.bones[weakest - vertex.weights] = static_cast<std::uint8_t>(bone);
            }
        }
        float sum = 0;
        for (const float weight : vertex.weights) {
            sum += weight;
        }
        for (float& weight : vertex.weights) {
            weight /= sum > 0 ? sum : 1;
        }
    }
    return true;
}

static Mtx inverse(const Mtx& mtx) {
    const auto& m = mtx.m;
    Mtx out = {};
    // the turn and scale: cofactors over the determinant
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            const int a = (column + 1) % 3, b = (column + 2) % 3;
            const int c = (row + 1) % 3, d = (row + 2) % 3;
            out.m[row][column] = m[a][c] * m[b][d] - m[a][d] * m[b][c];
        }
    }
    const float determinant = m[0][0] * out.m[0][0] + m[0][1] * out.m[1][0] + m[0][2] * out.m[2][0];
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            out.m[row][column] /= determinant;
        }
        // the move
        for (int column = 0; column < 3; ++column) {
            out.m[row][3] -= out.m[row][column] * m[column][3];
        }
    }
    return out;
}

// Where each bone is when the skin is at rest: the matrices after the model's layers.
static void read_rest(File file, std::size_t at, Model& model) {
    for (int i = 0; i < model.bone_count; ++i) {
        Mtx rest;
        for (int j = 0; j < 12; ++j) {
            rest.m[j / 4][j % 4] = be_float(file, at + i * matrix_size + j * 4);
        }
        model.rest_inverse.push_back(inverse(rest));
    }
}

// A skinned or effective shape's strips: each a count, then offsets into the vertices. `at` goes on
// from shape to shape.
static bool read_index_lists(File file, std::size_t shape, bool small, std::size_t& at,
                             Model& model) {
    const std::size_t word = small ? 2 : 4;
    const int present = be8(file, shape + 0x13);
    std::vector<std::uint32_t> corners;
    for (int i = 0; i < 2; ++i) {
        if (!(present & 1 << i)) {
            continue;
        }
        const std::size_t end = at + be32(file, shape + 0x28 + i * 4) * word;
        if (end > file.size()) {
            return false;
        }
        while (at < end) {
            const std::size_t count = small ? be16(file, at) : be32(file, at);
            at += word;
            if (count > (end - at) / word) {
                return false;
            }
            corners.clear();
            for (std::size_t j = 0; j < count; ++j) {
                const std::uint32_t offset = small ? be16(file, at) : be32(file, at);
                corners.push_back(offset / (small ? 0x20 : 0x40));
                at += word;
                if (corners.back() >= model.vertices.size()) {
                    return false;
                }
            }
            add_strip(model, corners, i == 1);
        }
    }
    return true;
}

static Wrap to_wrap(std::uint32_t bits) {
    switch (bits & 3) {
    case 1:
        return Wrap::repeat;
    case 2:
        return Wrap::mirror;
    default:
        return Wrap::clamp;
    }
}

// decomp: init_tev_layer_texobj, build_tev_material; decomp2: fn_8006877C
static ModelLayer read_layer(File file, std::size_t at, const std::uint8_t specular[4],
                             std::size_t texture_count, int game) {
    ModelLayer layer;
    layer.flags = be32(file, at);
    layer.texture = be16(file, at + 4) < texture_count ? be16(file, at + 4) : -1;
    layer.lod_bias = static_cast<float>(static_cast<std::int8_t>(be8(file, at + 6))) / 10;
    layer.wrap_u = to_wrap(layer.flags >> 2);
    layer.wrap_v = to_wrap(layer.flags >> 4);
    layer.nearest = layer.flags & layer_nearest;
    layer.mips = (layer.flags >> 7 & 0xF) != 0;
    if (game == 2) {
        layer.scrolls = layer.flags & layer_scrolls;
        layer.id = be8(file, at + 0xD);
    }

    // the specular colour, white when it is black
    if (specular[0] || specular[1] || specular[2]) {
        std::copy_n(specular, 3, layer.tint);
    }
    if (layer.flags & layer_alpha) {
        layer.kind = LayerKind::alpha;
        layer.channel = game == 2 ? layer.flags >> 18 & 3 : 0;
    } else if (layer.flags & layer_bump) {
        // two shapes in game 2; the bump is left out of it
        layer.colour = LayerColour::add;
        layer.alpha = LayerAlpha::keep;
    } else if (layer.flags & layer_view_specular) {
        layer.kind = LayerKind::view_specular;
        if (game == 2) {
            const std::uint8_t strength =
                layer.flags & layer_has_strength ? be8(file, at + 0xC) : 0x80;
            std::fill_n(layer.tint, 3, strength);
        }
    } else if (layer.flags & layer_world_specular) {
        layer.kind = LayerKind::world_specular;
    } else if (game == 2) {
        const std::uint32_t modes = be32(file, at + 0x10);
        layer.colour = static_cast<LayerColour>(std::min(modes & 0xF, 4u));
        layer.alpha = static_cast<LayerAlpha>(std::min(modes >> 4 & 0xF, 5u));
    }
    return layer;
}

// Everything about a shape but its triangles.
// decomp: build_tev_material, set_tev_material_ambient_colors
static ModelShape read_shape(File file, std::size_t at, std::size_t layers, int model_layer_count,
                             std::size_t texture_count, int game) {
    ModelShape shape;
    const std::uint32_t flags = be32(file, at);
    const bool simple = flags & shape_simple || be8(file, at + 0x12) == 0;
    shape.cull = flags & shape_double_sided ? Cull::none : Cull::back;
    shape.lit = !(flags & shape_unlit);
    shape.fog = !(flags & shape_no_fog);
    shape.vertex_colours = be32(file, at + 0x1C) & has_colour;
    shape.own_colours = flags & shape_own_colours || simple;
    if (shape.own_colours) {
        read_colour(file, at + 4, shape.material);
    }
    if (flags & shape_own_colours) {
        read_colour(file, at + 8, shape.ambient);
    }
    shape.material[3] = shape.ambient[3] = 255;
    read_colour(file, at + 0xC, shape.specular);
    shape.alpha = static_cast<float>(be8(file, at + 0x11)) / 255;
    shape.part = be8(file, at + 0x15);
    shape.origin = read_vec3(file, at + 0x30, false, 1);
    const std::uint32_t factors = be32(file, at + 0x40);
    if (flags & shape_own_src) {
        shape.src = static_cast<Factor>(factors & 7);
    }
    if (flags & shape_own_dst) {
        shape.dst = static_cast<Factor>(factors >> 4 & 7);
    }
    if (simple) {
        return shape;
    }
    for (int i = 0; i < std::min<int>(be8(file, at + 0x12), 3); ++i) {
        const int index = be16(file, at + 0x16 + i * 2);
        if (index >= model_layer_count) {
            break;
        }
        shape.layers[i] =
            read_layer(file, layers + index * layer_size, shape.specular, texture_count, game);
        shape.layer_count += 1;
    }
    return shape;
}

// decomp: draw_shape, draw_effective_shape
static bool read_model(File file, std::size_t at, std::size_t texture_count, int game,
                       Model& model) {
    if (be32(file, at) != 0x47434D46) { // "GCMF"
        return false;
    }
    const std::uint32_t flags = be32(file, at + 4);
    model.centre = read_vec3(file, at + 8, false, 1);
    model.radius = be_float(file, at + 0x14);
    const int layer_count = be16(file, at + 0x18);
    const int opaque_count = be16(file, at + 0x1A);
    const int shape_count = opaque_count + be16(file, at + 0x1C);
    model.bone_count = be8(file, at + 0x1E);
    const std::size_t layers = at + model_header_size;
    const std::size_t info = at + be32(file, at + 0x20);
    const bool small = game == 2 && flags & model_16_bit;
    const bool listed = flags & (model_skinned | model_effective); // has one list of vertices

    std::uint8_t slots[8];
    std::fill_n(slots, 8, std::uint8_t{0xFF});
    if (flags & model_stitched) {
        set_slots(file, at + 0x28, slots);
    }
    std::size_t index_at = info + be32(file, info + 0xC);
    if (listed && !read_vertex_list(file, info, small, model)) {
        return false;
    }
    if (flags & model_skinned) {
        if (!read_influences(file, info, model)) {
            return false;
        }
        read_rest(file, layers + layer_count * layer_size, model);
        // decomp2: fn_80069964, the bones' parents
        const std::size_t parents = info + be32(file, info + 0x10);
        for (int i = 0; i < model.bone_count && parents + i * 2 + 2 <= file.size(); ++i) {
            const int parent = static_cast<std::int16_t>(be16(file, parents + i * 2));
            model.bone_parents.push_back(parent < i ? parent : -1);
        }
    }
    model.moving_vertices = flags & model_effective;

    std::size_t shape_at = listed ? info + vertex_info_size : info;
    for (int i = 0; i < shape_count; ++i) {
        if (shape_at > file.size()) {
            return false;
        }
        ModelShape shape = read_shape(file, shape_at, layers, layer_count, texture_count, game);
        shape.translucent = i >= opaque_count;
        shape.first_index = static_cast<std::uint32_t>(model.indices.size());
        if (listed) {
            if (!read_index_lists(file, shape_at, small, index_at, model)) {
                return false;
            }
            shape_at += shape_size;
        } else if (!read_shape_lists(file, shape_at, slots, model)) {
            return false;
        }
        shape.index_count = static_cast<std::uint32_t>(model.indices.size()) - shape.first_index;
        model.shapes.push_back(shape);
    }
    return true;
}

// The count and where the models start, an entry a model (model, name), the names, then the models.
bool load_gma(File gma, File tpl, ModelSet& out, std::string& error, int game) {
    out = {};
    if (!tpl.empty() && !load_tpl(tpl, out.textures, error)) {
        return false;
    }
    const std::size_t count = be32(gma, 0);
    const std::size_t models = be32(gma, 4);
    if (gma.size() < 8 || count > (gma.size() - 8) / 8) {
        error = "not a .gma";
        return false;
    }
    out.models.resize(count);
    const std::size_t names = 8 + count * 8;
    for (std::size_t i = 0; i < count; ++i) {
        const std::size_t offset = be32(gma, 8 + i * 8);
        if (offset == no_model) {
            continue;
        }
        Model& model = out.models[i];
        for (std::size_t at = names + be32(gma, 12 + i * 8); be8(gma, at); ++at) {
            model.name += static_cast<char>(gma[at]);
        }
        if (!read_model(gma, models + offset, out.textures.size(), game, model)) {
            error = "the model " + model.name + " can't be read";
            return false;
        }
    }
    return true;
}
