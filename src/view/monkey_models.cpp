#include "view/monkey_models.hpp"

#include "disc/big_endian.hpp"
#include "disc/disc.hpp"
#include "formats/model.hpp"
#include "render/renderer.hpp"

#include <algorithm>
#include <cstring>
#include <iterator>

static bool load_models(const Disc& disc, const std::string& name, ModelSet& set,
                        std::string& error) {
    std::vector<std::uint8_t> gma, tpl;
    return disc_read_lz(disc, "test/ape/" + name + ".gma.lz", gma, error) &&
           disc_read_lz(disc, "test/ape/" + name + ".tpl.lz", tpl, error) &&
           load_gma(gma, tpl, set, error);
}

static void paint(ModelShape& shape, const std::uint8_t colour[4]) {
    std::copy_n(colour, 4, shape.material);
    std::copy_n(colour, 4, shape.ambient);
    shape.own_colours = true;
}

// MeeMee's skirt: the body's plain shape with a full red in it
// decomp: u_find_some_mesh_with_red, recolor_ape_shirt
static void paint_skirt(Model& model, int shirt) {
    static constexpr std::uint8_t colours[shirt_colours][4] = {
        {255, 127, 191, 255}, {76, 153, 255, 255}, {229, 165, 76, 255}, {76, 178, 76, 255}};
    for (ModelShape& shape : model.shapes) {
        if (shape.layer_count == 0 && shape.material[0] == 255) {
            paint(shape, colours[shirt]);
            return;
        }
    }
}

static constexpr std::uint8_t suit_colours[shirt_colours][4] = {
    {255, 243, 220, 255}, {170, 194, 237, 255}, {255, 233, 127, 255}, {178, 225, 157, 255}};

// Baby's suit: the first two shapes with no picture
// decomp: assign_shape_colors_1, assign_shape_colors_2
static void paint_suit(Model& model, int shirt) {
    int painted = 0;
    for (ModelShape& shape : model.shapes) {
        if (!shape.translucent && shape.layer_count == 0 && painted < 2) {
            paint(shape, suit_colours[shirt]);
            painted += 1;
        }
    }
}

// decomp: draw_head
static void paint_face(Model& model, int shirt) {
    for (ModelShape& shape : model.shapes) {
        if (shape.layer_count == 0 && shape.alpha >= 1) {
            paint(shape, suit_colours[shirt]);
        }
    }
}

// decomp: find_shirt_materials_in_gma, recolor_ape_shirt
static void change_picture(Model& model, int from, int to) {
    for (ModelShape& shape : model.shapes) {
        for (int i = 0; i < shape.layer_count; ++i) {
            if (shape.layers[i].texture == from) {
                shape.layers[i].texture = to;
            }
        }
    }
}

// decomp: load_character_resources, shirtTexIndexes
bool load_monkey_file(const Disc& disc, Monkey monkey, bool far, ModelSet& set, MonkeyFile& file,
                      std::string& error) {
    static const char* const names[monkey_count][2] = {
        {"boy_h", "boy_l"}, {"gal_h", "gal_l"}, {"kid_h", "kid_l"}, {"gor_h", "gor_l"}};
    static const char* const shirt_files[monkey_count] = {"boy_ch", nullptr, "kid_ch", "gor_ch"};
    // the shirt's picture in the body's file, then each colour's in the shirt file
    static constexpr int shirt_pictures[monkey_count][2][shirt_colours] = {
        {{9, 1, 3, 2}, {7, 5, 7, 6}},
        {},
        {{10, 1, 3, 2}, {4, 9, 11, 10}},
        {{1, 1, 3, 2}, {7, 1, 3, 2}}};
    const int m = static_cast<int>(monkey);
    if (!load_models(disc, names[m][far], set, error)) {
        return false;
    }
    file.model_count = static_cast<int>(set.models.size());

    const MonkeyBody* const bodies = &monkey_bodies[m][far ? 2 : 0];
    // the bodies have a little loose square, which the original happened to draw inside an ear
    for (int detail = 0; detail < 2; ++detail) {
        std::vector<ModelShape>& shapes =
            set.models[static_cast<std::size_t>(bodies[detail].model)].shapes;
        std::erase_if(shapes, [](const ModelShape& shape) {
            return shape.layer_count == 0 && shape.index_count == 6;
        });
    }

    // the models in the shirt's colour
    file.coloured = {bodies[0].model, bodies[1].model};
    if (monkey == Monkey::baby) {
        for (int detail = 0; detail < 2; ++detail) {
            for (int i = 0; i < bodies[detail].part_count; ++i) {
                const BodyPart& part = bodies[detail].parts[i];
                if (part.kind != PartKind::eyes) {
                    file.coloured.push_back(part.model);
                }
            }
        }
    }
    std::sort(file.coloured.begin(), file.coloured.end());
    file.coloured.erase(std::unique(file.coloured.begin(), file.coloured.end()),
                        file.coloured.end());

    // their pictures
    const int first_shirt = static_cast<int>(set.textures.size());
    if (shirt_files[m]) {
        std::vector<std::uint8_t> tpl;
        std::vector<Texture> shirts;
        const std::string path = std::string("test/ape/") + shirt_files[m] + ".tpl.lz";
        if (!disc_read_lz(disc, path, tpl, error) || !load_tpl(tpl, shirts, error)) {
            return false;
        }
        std::move(shirts.begin(), shirts.end(), std::back_inserter(set.textures));
    }

    // a copy of each in each colour but the first
    for (int shirt = 1; shirt < shirt_colours; ++shirt) {
        for (const int number : file.coloured) {
            const Model copy = set.models[static_cast<std::size_t>(number)];
            set.models.push_back(copy);
        }
    }
    const int count = static_cast<int>(file.coloured.size());
    for (int shirt = 0; shirt < shirt_colours; ++shirt) {
        for (int i = 0; i < count; ++i) {
            const int number =
                shirt == 0 ? file.coloured[i] : file.model_count + (shirt - 1) * count + i;
            Model& model = set.models[static_cast<std::size_t>(number)];
            const bool body =
                file.coloured[i] == bodies[0].model || file.coloured[i] == bodies[1].model;
            if (monkey == Monkey::meemee) {
                paint_skirt(model, shirt);
            } else if (!body) {
                paint_suit(model, shirt);
            } else if (shirt > 0) {
                const int* pictures = shirt_pictures[m][far];
                change_picture(model, pictures[0], first_shirt + pictures[shirt]);
            }
        }
    }
    return true;
}

// an expression's head in face_p.lz, and the points of it that move: from `address` in the program,
// each the point's place in the plain face and in the expression
struct FaceMorph {
    int model; // -1: none
    int point_count;
    std::uint32_t address;
};

// decomp: lbl_801C695C to lbl_801C6A9C
static constexpr FaceMorph face_morphs[2][monkey_count][expression_count] = {
    {{{0, 0xB3, 0x8012C234},
      {8, 0x15D, 0x8012346C},
      {7, 0x19C, 0x80118D0C},
      {1, 0x112, 0x80130AEC}},
     {{2, 0x28, 0x8013EB94}, {10, 0x83, 0x8013B65C}, {9, 0x94, 0x80137A3C}, {3, 0x7A, 0x8013FBD4}},
     {{-1, 0, 0}, {12, 0x78, 0x8015A11C}, {11, 0x5C, 0x80157BBC}, {4, 0x5E, 0x8015D1DC}},
     {{16, 0x102, 0x8014D184},
      {15, 0xF1, 0x80146F9C},
      {13, 0xA3, 0x80142D64},
      {17, 0xA1, 0x80153A54}}},
    {{{29, 0x38, 0x80161684},
      {28, 0x4B, 0x801649B4},
      {26, 0x4B, 0x8015F80C},
      {30, 0x46, 0x80162D44}},
     {{34, 0x1E, 0x80168C54},
      {33, 0x15, 0x801683CC},
      {31, 0x44, 0x8016682C},
      {35, 0x37, 0x80169884}},
     {{-1, 0, 0}, {38, 0x15, 0x8016F454}, {36, 0x15, 0x8016EBCC}, {39, 0x46, 0x8016FCDC}},
     {{21, 0x24, 0x8016CEF4},
      {20, 0x26, 0x8016BF84},
      {18, 0x29, 0x8016AEDC},
      {22, 0x23, 0x8016DD94}}},
};

// all the plain ones come first, in load_monkey_faces's order, then Baby's near ones in the other
// colours of suit
int face_model(bool far, Monkey monkey, Expression expression, int step, int shirt) {
    const int m = static_cast<int>(monkey);
    const int e = static_cast<int>(expression);
    if (face_morphs[far][m][e].model < 0) {
        return -1;
    }
    if (shirt > 0 && monkey == Monkey::baby && !far) {
        const int plain = face_steps * 2 * monkey_count * expression_count;
        return plain + ((shirt - 1) * face_steps + step) * expression_count + e;
    }
    return ((step * 2 + far) * monkey_count + m) * expression_count + e;
}

static void put_float(std::vector<std::uint8_t>& file, std::size_t at, float value) {
    std::uint32_t bits;
    std::memcpy(&bits, &value, 4);
    for (int i = 0; i < 4; ++i) {
        file[at + static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(bits >> (24 - 8 * i));
    }
}

// moves a head's points in the file itself, before it is made into models
// decomp: u_facial_expression_model_distort
static bool move_face(const Disc& disc, const FaceMorph& morph, float plain,
                      std::vector<std::uint8_t>& file, std::string& error) {
    constexpr std::size_t point_size = 0x68;
    std::vector<std::uint8_t> points(static_cast<std::size_t>(morph.point_count) * point_size);
    if (!disc_read_program(disc, morph.address, points.data(), points.size(), error)) {
        return false;
    }
    const std::size_t model = be32(file, 4 + 4 * static_cast<std::size_t>(morph.model));
    // x, y, z from one place in the table, to another in the file
    const auto blend = [&](std::size_t from, std::size_t to) {
        for (std::size_t i = 0; i < 3; ++i) {
            const float whole = be_float(points, from + 4 * i);
            put_float(file, to + 4 * i,
                      whole + (be_float(points, from + 12 + 4 * i) - whole) * plain);
        }
    };
    for (std::size_t point = 0; point < points.size(); point += point_size) {
        // up to three vertices share the point, each with its own normal
        for (std::size_t i = 0; i < 3; ++i) {
            const int offset = static_cast<std::int16_t>(be16(points, point + 0x60 + 2 * i));
            if (offset == -1) {
                break;
            }
            const std::size_t vertex = model + static_cast<std::size_t>(offset & ~3);
            if (vertex + 24 > file.size()) {
                error = "face_p.lz: a face's point is past the end";
                return false;
            }
            blend(point, vertex);
            blend(point + 0x18 + 0x18 * i, vertex + 12);
            // the low bit says the point and its normal are in the list here, not referred to
            file[vertex + 3] |= 1;
            file[vertex + 15] |= 1;
        }
    }
    return true;
}

bool load_monkey_faces(const Disc& disc, ModelSet& set, std::string& error) {
    std::vector<std::uint8_t> file, tpl;
    if (!disc_read_lz(disc, "test/ape/face_p.lz", file, error) ||
        !disc_read_lz(disc, "test/ape/face.lz", tpl, error)) {
        return false;
    }
    for (int step = 0; step < face_steps; ++step) {
        const float plain = 1 - static_cast<float>(step + 1) / face_steps;
        for (const auto& side : face_morphs) {
            for (const auto& monkey : side) {
                for (const FaceMorph& morph : monkey) {
                    if (morph.model >= 0 && !move_face(disc, morph, plain, file, error)) {
                        return false;
                    }
                }
            }
        }
        ModelSet moved;
        if (!load_naomi(file, tpl, moved, error)) {
            return false;
        }
        for (const auto& side : face_morphs) {
            for (const auto& monkey : side) {
                for (const FaceMorph& morph : monkey) {
                    set.models.push_back(morph.model >= 0
                                             ? moved.models[static_cast<std::size_t>(morph.model)]
                                             : Model{});
                }
            }
        }
        if (step == 0) {
            set.textures = std::move(moved.textures);
        }
    }

    // Baby's suit goes round the face
    for (int shirt = 1; shirt < shirt_colours; ++shirt) {
        for (int step = 0; step < face_steps; ++step) {
            for (int e = 0; e < expression_count; ++e) {
                const int plain =
                    face_model(false, Monkey::baby, static_cast<Expression>(e), step, 0);
                Model model;
                if (plain >= 0) {
                    model = set.models[static_cast<std::size_t>(plain)];
                    paint_face(model, shirt);
                }
                set.models.push_back(model);
            }
        }
    }
    for (int step = 0; step < face_steps; ++step) {
        for (int e = 0; e < expression_count; ++e) {
            const int plain = face_model(false, Monkey::baby, static_cast<Expression>(e), step, 0);
            if (plain >= 0) {
                paint_face(set.models[static_cast<std::size_t>(plain)], 0);
            }
        }
    }
    return true;
}

bool load_monkey_models(const Disc& disc, Renderer& renderer, MonkeyModels& out,
                        std::string& error) {
    for (int monkey = 0; monkey < monkey_count; ++monkey) {
        for (int far = 0; far < 2; ++far) {
            ModelSet set;
            MonkeyFile& file = out.files[monkey][far];
            if (!load_monkey_file(disc, static_cast<Monkey>(monkey), far != 0, set, file, error)) {
                return false;
            }
            file.first = renderer_upload_models(renderer, set);
        }
    }
    ModelSet faces;
    if (!load_monkey_faces(disc, faces, error)) {
        return false;
    }
    out.faces = renderer_upload_models(renderer, faces);
    return true;
}
