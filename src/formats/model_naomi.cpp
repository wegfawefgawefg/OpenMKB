// The older models, from the arcade machine's library. The structures are in
// the SMB1 decomp/src/nl2ngc.h, how they draw in nl2ngc.c.
#include "disc/big_endian.hpp"
#include "formats/model.hpp"

#include <algorithm>

using File = std::span<const std::uint8_t>;

// texture flags
static constexpr std::uint32_t texture_clamp_v = 1 << 15;
static constexpr std::uint32_t texture_clamp_u = 1 << 16;
static constexpr std::uint32_t texture_mirror_v = 1 << 17;
static constexpr std::uint32_t texture_mirror_u = 1 << 18;

// flags of a run of faces
static constexpr std::uint32_t run_quads = 1 << 2;
static constexpr std::uint32_t run_triangles = 1 << 3;
static constexpr std::uint32_t run_strip = 1 << 4;

// a mesh's type; any other is lit
static constexpr std::int32_t type_unlit = -1;
static constexpr std::int32_t type_not_drawn = -2;
static constexpr std::int32_t type_vertex_colours = -3;

static constexpr std::size_t model_header_size = 0x18;
static constexpr std::size_t mesh_header_size = 0x50;

static Vec3 read_vec3(File file, std::size_t at) {
    return {be_float(file, at), be_float(file, at + 4), be_float(file, at + 8)};
}

static std::uint8_t to_byte(float value) {
    return static_cast<std::uint8_t>(std::clamp(value, 0.0f, 1.0f) * 255);
}

// A vertex is 32 bytes here, or 8 bytes that say how far off one seen before is. The lowest bit of
// x tells which.
static std::uint32_t read_vertex(File file, std::size_t& at, bool colours, Model& model) {
    std::size_t from = at;
    if (be32(file, at) & 1) {
        at += 32;
    } else {
        from = at + 8 + static_cast<std::int32_t>(be32(file, at + 4));
        at += 8;
    }
    ModelVertex vertex = {};
    vertex.position = read_vec3(file, from);
    std::fill_n(vertex.colour, 4, std::uint8_t{255});
    if (colours) {
        vertex.colour[0] = be8(file, from + 0x11);
        vertex.colour[1] = be8(file, from + 0x12);
        vertex.colour[2] = be8(file, from + 0x13);
        vertex.colour[3] = be8(file, from + 0x10);
    } else {
        vertex.normal = read_vec3(file, from + 0xC);
    }
    vertex.uv[0][0] = be_float(file, from + 0x18);
    vertex.uv[0][1] = 1 - be_float(file, from + 0x1C); // the arcade's v goes up
    model.vertices.push_back(vertex);
    return static_cast<std::uint32_t>(model.vertices.size() - 1);
}

static void add_triangle(Model& model, std::uint32_t a, std::uint32_t b, std::uint32_t c,
                         bool flip) {
    model.indices.push_back(a);
    model.indices.push_back(flip ? c : b);
    model.indices.push_back(flip ? b : c);
}

// decomp: nlObjPut_PutStrip, nlObjPut_PutStrip_VTC
static bool read_run(File file, std::size_t& at, bool colours, bool flip, Model& model) {
    const std::uint32_t flags = be32(file, at);
    const std::uint32_t faces = be32(file, at + 4);
    at += 8;
    const std::uint32_t corners = flags & run_strip ? faces : flags & run_triangles ? 3 : 4;
    if (!(flags & (run_strip | run_triangles | run_quads)) || faces > file.size() / 8) {
        return false;
    }
    for (std::uint32_t face = 0; face < (flags & run_strip ? 1 : faces); ++face) {
        const auto first = static_cast<std::uint32_t>(model.vertices.size());
        for (std::uint32_t i = 0; i < corners; ++i) {
            read_vertex(file, at, colours, model);
        }
        if (flags & run_strip) {
            for (std::uint32_t i = 2; i < corners; ++i) {
                const bool reversed = (i % 2 == 1) != flip;
                add_triangle(model, first + i - 2, first + i - 1, first + i, reversed);
            }
        } else {
            for (std::uint32_t i = 2; i < corners; ++i) {
                add_triangle(model, first, first + i - 1, first + i, flip);
            }
        }
    }
    return true;
}

static Wrap to_wrap(std::uint32_t flags, std::uint32_t clamp, std::uint32_t mirror) {
    if (flags & clamp) {
        return Wrap::clamp;
    }
    return flags & mirror ? Wrap::mirror : Wrap::repeat;
}

// decomp: nlObjPut_SetMaterial, nlObjPutLoadTexture
static ModelShape read_material(File file, std::size_t mesh, std::size_t texture_count) {
    ModelShape shape;
    const std::uint32_t texture_flags = be32(file, mesh + 8);
    const auto texture = static_cast<std::int32_t>(be32(file, mesh + 0x20));
    const auto type = static_cast<std::int32_t>(be32(file, mesh + 0x24));
    shape.lit = type != type_unlit && type != type_vertex_colours;
    shape.vertex_colours = type == type_vertex_colours;
    shape.own_colours = true;
    std::fill_n(shape.ambient, 3, to_byte(be_float(file, mesh + 0x28)));
    for (int i = 0; i < 3; ++i) {
        shape.material[i] = to_byte(be_float(file, mesh + 0x30 + i * 4));
    }
    shape.alpha = be_float(file, mesh + 0x2C);

    // blending
    shape.translucent = be32(file, mesh) >> 24 & 7;
    if (shape.translucent) {
        shape.src = static_cast<Factor>(texture_flags >> 29);
        shape.dst = static_cast<Factor>(texture_flags >> 26 & 7);
    } else {
        shape.src = Factor::one;
        shape.dst = Factor::zero;
    }

    // the texture
    if (texture < 0) {
        return shape;
    }
    shape.layer_count = 1;
    ModelLayer& layer = shape.layers[0];
    layer.flags = texture_flags;
    layer.texture = static_cast<std::size_t>(texture) < texture_count ? texture : -1;
    layer.wrap_u = to_wrap(texture_flags, texture_clamp_u, texture_mirror_u);
    layer.wrap_v = to_wrap(texture_flags, texture_clamp_v, texture_mirror_v);
    layer.nearest = (texture_flags >> 13 & 3) == 0;
    layer.scrolls = false;
    switch (texture_flags >> 6 & 3) {
    case 0: // the texture alone
        shape.lit = shape.vertex_colours = false;
        std::fill_n(shape.material, 3, std::uint8_t{255});
        layer.alpha = LayerAlpha::replace;
        break;
    case 1:
        layer.alpha = LayerAlpha::replace;
        break;
    default: // 2, which nothing uses, and 3
        break;
    }
    return shape;
}

// Meshes follow one another: a material, then runs of faces, each with the side it hides.
// decomp: nlObjPut_OpaqueList, nlObjPut_TrnslList
static bool read_model(File file, std::size_t at, std::size_t texture_count, Model& model) {
    model.centre = read_vec3(file, at + 8);
    model.radius = be_float(file, at + 0x14);
    for (std::size_t mesh = at + model_header_size; be32(file, mesh) != 0;) {
        const std::size_t size = be32(file, mesh + 0x4C);
        std::size_t run = mesh + mesh_header_size;
        if (run > file.size() || size > file.size() - run) {
            return false;
        }
        const std::size_t end = run + size;
        const bool drawn = static_cast<std::int32_t>(be32(file, mesh + 0x24)) != type_not_drawn;
        ModelShape shape = read_material(file, mesh, texture_count);
        shape.origin = model.centre;
        shape.first_index = static_cast<std::uint32_t>(model.indices.size());
        while (drawn && run < end) {
            // it hides neither side (1), the counterclockwise one (2) or the clockwise one (3)
            const std::uint32_t hidden = be32(file, run) & 3;
            const Cull cull = hidden == 1 ? Cull::none : Cull::back;
            // a new shape where that changes between one side and neither
            const auto index = static_cast<std::uint32_t>(model.indices.size());
            if (cull != shape.cull && index > shape.first_index) {
                shape.index_count = index - shape.first_index;
                model.shapes.push_back(shape);
                shape.first_index = index;
            }
            shape.cull = cull;
            if (!read_run(file, run, shape.vertex_colours, hidden != 3, model)) {
                return false;
            }
        }
        shape.index_count = static_cast<std::uint32_t>(model.indices.size()) - shape.first_index;
        if (shape.index_count > 0) {
            model.shapes.push_back(shape);
        }
        mesh = end;
    }
    return true;
}

// Every mesh of model `index`: the word at `field` (0 its flags, 4 its depth test, 8 its texture's
// flags) kept by `keep` and `set` added. decomp: MTEfcChangeAttributePC, ITI, TI
void change_naomi_meshes(std::span<std::uint8_t> models, std::size_t index, std::size_t field, std::uint32_t keep,
                         std::uint32_t set) {
    const File file = models;
    std::size_t entry = 4;
    for (std::size_t i = 0; i < index && be32(file, entry) != 0; ++i) {
        entry += 4;
    }
    const std::size_t at = be32(file, entry);
    if (at == 0 || at > models.size() || be32(file, at) == 0xFFFFFFFF) {
        return;
    }
    for (std::size_t mesh = at + model_header_size; mesh + mesh_header_size <= models.size() && be32(file, mesh) != 0;) {
        const std::size_t word = mesh + field;
        const std::uint32_t value = (be32(file, word) & keep) | set;
        for (int b = 0; b < 4; ++b) {
            models[word + static_cast<std::size_t>(b)] = static_cast<std::uint8_t>(value >> (24 - 8 * b));
        }
        mesh += mesh_header_size + be32(file, mesh + 0x4C);
    }
}

// Where the models are, from byte 4 until a 0. Where a model's name is, is 8 bytes before it.
// decomp: nlObjModelListInit
bool load_naomi(File models, File tpl, ModelSet& out, std::string& error) {
    out = {};
    if (!tpl.empty() && !load_tpl(tpl, out.textures, error)) {
        return false;
    }
    for (std::size_t entry = 4; be32(models, entry) != 0; entry += 4) {
        const std::size_t at = be32(models, entry);
        Model model;
        if (at < 8 || at > models.size()) {
            error = "not a file of models";
            return false;
        }
        for (std::size_t name = be32(models, at - 8) + 4; be8(models, name); ++name) {
            model.name += static_cast<char>(models[name]); // past an "obj_"
        }
        const bool gap = be32(models, at) == 0xFFFFFFFF;
        if (!gap && !read_model(models, at, out.textures.size(), model)) {
            error = "the model " + model.name + " can't be read";
            return false;
        }
        out.models.push_back(std::move(model));
    }
    // opaque shapes first, as in a GMA
    for (Model& model : out.models) {
        std::stable_partition(model.shapes.begin(), model.shapes.end(),
                              [](const ModelShape& shape) { return !shape.translucent; });
    }
    return true;
}
