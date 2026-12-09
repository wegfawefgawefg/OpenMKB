#include "view/ball.hpp"

#include "disc/disc.hpp"
#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "render/renderer.hpp"

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <cmath>

static int find_model(const ModelSet& set, const std::string& name) {
    for (std::size_t i = 0; i < set.models.size(); ++i) {
        if (set.models[i].name == name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// the three details of a shell; only four colours have the coarser two
static bool find_shell(ModelSet& set, const std::string& name, int out[ball_details],
                       std::string& error) {
    out[0] = find_model(set, name);
    if (out[0] < 0) {
        error = "common.gma: no " + name;
        return false;
    }
    for (int detail = 1; detail < ball_details; ++detail) {
        const int coarse = find_model(set, name + "_L" + std::to_string(detail + 1));
        out[detail] = coarse >= 0 ? coarse : out[0];
    }
    // all from the middle, so that a ball's shells sort together and keep draw_ball's order
    for (int detail = 0; detail < ball_details; ++detail) {
        for (ModelShape& shape : set.models[static_cast<std::size_t>(out[detail])].shapes) {
            shape.origin = {0, 0, 0};
        }
    }
    return true;
}

// decomp: coloredBallPartModelIDs, clearHemisphereInsideParts
bool find_ball_models(ModelSet& common, BallModels& out, std::string& error) {
    static const char* const names[ball_colours] = {"RED", "BLU", "YEL", "GRE", "PUR",
                                                    "SKY", "ORA", "BPU", "RPU", "YG"};
    static const char* const edges[ball_colours] = {"01_RED", "07_BLU", "03_YEL", "05_GRE",
                                                    "09_PUR", "06_SKY", "02_ORA", "08_BPU",
                                                    "10_RPU", "04_YG"};
    for (int i = 0; i < ball_colours; ++i) {
        BallColour& colour = out.colours[i];
        const std::string name = names[i];
        if (!find_shell(common, name + "_HEMI_INSIDE", colour.inside, error) ||
            !find_shell(common, name + "_HEMI_OUTSIDE", colour.outside, error) ||
            !find_shell(common, std::string("SPHERE_EDGE_") + edges[i], colour.edge, error)) {
            return false;
        }
    }
    return find_shell(common, "CLEAR_HEMI_INSIDE", out.clear_inside, error) &&
           find_shell(common, "CLEAR_HEMI_OUTSIDE", out.clear_outside, error);
}

// decomp2: ball_colors
static constexpr std::uint8_t ball2_rgb[ball_colours][3] = {
    {0xFF, 0x00, 0x00}, {0x00, 0x4C, 0xFF}, {0xFF, 0xE5, 0x00}, {0x00, 0xCC, 0x00}, {0x00, 0xCC, 0xCC},
    {0xFF, 0x00, 0xCC}, {0x19, 0x33, 0x33}, {0xFF, 0xFF, 0xE5}, {0xB2, 0x00, 0xFF}, {0xB2, 0xFF, 0x00}};
static constexpr std::size_t ball2_first_model = 0x14, ball2_highlight = 0x13;
static constexpr int ball2_clear_copy = 8; // 0x1B with every shape's alpha 90
// decomp2: s_ballInsideModels, s_ballOutsideModels, as copies of a colour
static constexpr int ball2_insides[ball2_kinds] = {1, 2, 3, 0, -1};
static constexpr int ball2_outsides[ball2_kinds] = {5, 6, 7, 4, ball2_clear_copy};
// decomp2: s_ballColoredHalfModels and s_ballClearHalfModels, as halves from 0x0F and 0x0B
static constexpr std::size_t ball2_coloured_half = 0x0F, ball2_clear_half = 0x0B;
static constexpr int ball2_halves[ball2_kinds] = {1, 2, 3, 0, 3};
// how the shell is lit. decomp2: s_ballEnv.mode
enum class ShellMode : int { whole, half, clear };
// the shell's alpha on parts 0 and 1, and on 4 and 5, by mode (decomp2: s_shellAlphasA and B)
static constexpr float shell_alphas[3][2] = {
    {0xC0 / 255.0f, 0x40 / 255.0f}, {0x40 / 255.0f, 0xC0 / 255.0f}, {0x40 / 255.0f, 0x5C / 255.0f}};

// decomp2: draw_ball_hemispheres' set_shape_colors and set_shape_alphas, on a copy for each colour
void load_ball2_models(const Disc& disc, Renderer& renderer, Ball2Models& out) {
    std::vector<std::uint8_t> gma, tpl;
    ModelSet common;
    std::string error;
    if (!disc_read(disc, "init/common.gma", gma, error) || !disc_read(disc, "init/common.tpl", tpl, error) ||
        !load_gma(gma, tpl, common, error, 2) || common.models.size() < ball2_first_model + ball2_clear_copy) {
        SDL_Log("game 2's balls: %s", error.c_str());
        return;
    }
    const std::vector<int> highlight = pictures_of(common.models[ball2_highlight]);
    if (highlight.empty()) {
        return;
    }
    std::vector<Model> copies, halves;
    for (const auto& rgb : ball2_rgb) {
        for (int copy = 0; copy < ball2_copies; ++copy) {
            const int from = copy == ball2_clear_copy ? ball2_outsides[2] : copy;
            Model model = common.models[ball2_first_model + static_cast<std::size_t>(from)];
            for (ModelShape& shape : model.shapes) {
                if (shape.part == 1 || shape.part == 3 || shape.part == 5) {
                    std::copy(std::begin(rgb), std::end(rgb), shape.material);
                    std::copy(std::begin(rgb), std::end(rgb), shape.ambient);
                    shape.own_colours = true;
                }
                if (copy == ball2_clear_copy) {
                    shape.alpha = 90 / 255.0f;
                }
                shape.origin = {0, 0, 0}; // from the middle, so that a ball's shells sort as put in
            }
            copies.push_back(std::move(model));
        }
        for (int half = 0; half < ball2_half_kinds; ++half) {
            Model model = common.models[ball2_coloured_half + static_cast<std::size_t>(half)];
            for (ModelShape& shape : model.shapes) {
                if (shape.part == 1 || shape.part == 3 || shape.part == 5) {
                    std::copy(std::begin(rgb), std::end(rgb), shape.material);
                    std::copy(std::begin(rgb), std::end(rgb), shape.ambient);
                    shape.own_colours = true;
                }
            }
            halves.push_back(std::move(model));
        }
    }
    for (int half = 0; half < ball2_half_kinds; ++half) {
        halves.push_back(common.models[ball2_clear_half + static_cast<std::size_t>(half)]);
    }
    for (int copy = 0; copy < ball2_copies; ++copy) {
        out.centres[copy] = copies[static_cast<std::size_t>(copy)].centre;
    }
    for (int half = 0; half < ball2_half_kinds; ++half) {
        out.half_centres[half] = halves[static_cast<std::size_t>(half)].centre;
        out.clear_centres[half] = halves[ball2_half_kinds * ball_colours + static_cast<std::size_t>(half)].centre;
    }
    const std::size_t whole_count = copies.size();
    for (Model& model : halves) {
        for (ModelShape& shape : model.shapes) {
            shape.origin = {0, 0, 0};
        }
        copies.push_back(std::move(model));
    }
    out.first = renderer_upload_models(renderer, just_models(common, copies));
    out.halves = out.first + static_cast<ModelId>(whole_count);
    out.highlight = renderer_upload_texture(renderer, common.textures[static_cast<std::size_t>(highlight[0])]);
}

// the scene's shell for these: one for every ball drawn alike. `way` is the model's middle, or with
// `ahead` the way to the light in camera space
static int ball2_surface(Scene& scene, TextureId highlight, ShellMode mode, Vec3 way, bool ahead, Colour shell) {
    const float(&alphas)[2] = shell_alphas[static_cast<int>(mode)];
    Surface surface;
    surface.kind = SurfaceKind::ball_shell;
    surface.pictures[0] = highlight;
    surface.layers[0][0] = shell.r;
    surface.layers[0][1] = shell.g;
    surface.layers[0][2] = shell.b;
    surface.layers[0][3] = shell.a;
    surface.layers[1][0] = alphas[0];
    surface.layers[1][1] = alphas[1];
    surface.layers[1][2] = static_cast<float>(mode);
    surface.layers[2][0] = way.x;
    surface.layers[2][1] = way.y;
    surface.layers[2][2] = way.z;
    surface.layers[2][3] = ahead ? 1.0f : 0.0f;
    for (std::size_t i = 0; i < scene.surfaces.size(); ++i) {
        const Surface& old = scene.surfaces[i];
        if (old.kind == surface.kind && old.pictures[0] == highlight &&
            std::equal(&old.layers[0][0], &old.layers[0][0] + 12, &surface.layers[0][0])) {
            return static_cast<int>(i);
        }
    }
    if (static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return -1;
    }
    scene.surfaces.push_back(surface);
    return static_cast<int>(scene.surfaces.size()) - 1;
}

static constexpr Vec3 light_ahead = {0, 0, -1}; // decomp2: set_light_dir_ahead

bool is_ball2(const Ball2Models& models, ModelId model) {
    return models.first >= 0 && model >= models.first && model < models.first + ball2_copies * ball_colours;
}

bool is_ball2_outside(const Ball2Models& models, ModelId model) {
    return is_ball2(models, model) && (model - models.first) % ball2_copies >= ball2_outsides[ball2_play];
}

void set_ball2_shell(Scene& scene, ModelDraw& draw, Colour shell) {
    if (draw.surface < 0 || draw.surface >= static_cast<int>(scene.surfaces.size()) ||
        scene.surfaces[static_cast<std::size_t>(draw.surface)].kind != SurfaceKind::ball_shell) {
        return;
    }
    const Surface old = scene.surfaces[static_cast<std::size_t>(draw.surface)];
    draw.surface = ball2_surface(scene, old.pictures[0], static_cast<ShellMode>(static_cast<int>(old.layers[1][2])),
                                 {old.layers[2][0], old.layers[2][1], old.layers[2][2]}, old.layers[2][3] != 0, shell);
}

int ball2_half_surface(const Ball2Models& models, Vec3 centre, Scene& scene) {
    return ball2_surface(scene, models.highlight, ShellMode::half, centre, false, {1, 1, 1, 1});
}

static ModelDraw ball2_draw(const BallLook& look) {
    ModelDraw draw;
    draw.transform = look.place;
    scale(draw.transform, {look.size, look.size, look.size});
    draw.colour = look.tint;
    draw.colour.a = (look.opacity * 0.5f + 0.5f) * look.tint.a;
    draw.add = look.glow;
    draw.sort = Sort::all;
    draw.sort_whole = true; // each drawn whole in its shapes' order: avdisp_draw_model_unculled_sort_none
    return draw;
}

// decomp2: draw_ball_colored_half, draw_ball_clear_half (ball_clear_half_draw_callback): mode 1, depth written
void draw_ball2_half(const Ball2Models& models, const BallLook& look, int kind, bool coloured, Scene& scene,
                     bool ahead) {
    if (models.halves < 0 || kind < 0 || kind >= ball2_kinds) {
        return;
    }
    const int half = ball2_halves[kind];
    ModelDraw draw = ball2_draw(look);
    draw.model = coloured ? models.halves + ball2_half_kinds * (look.colour % ball_colours) + half
                          : models.halves + ball2_half_kinds * ball_colours + half;
    const Vec3 centre = coloured ? models.half_centres[half] : models.clear_centres[half];
    draw.surface = ball2_surface(scene, models.highlight, ShellMode::half, ahead ? light_ahead : centre, ahead,
                                 {1, 1, 1, 1});
    scene.models.push_back(draw);
}

// decomp2: draw_ball_hemispheres, ball_draw_callback; draw_ball_hemispheres_fixed_light
void draw_ball2(const Ball2Models& models, const BallLook& look, int kind, Scene& scene, Colour shell, bool ahead) {
    if (models.first < 0 || kind < 0 || kind >= ball2_kinds) {
        return;
    }
    const ModelId first = models.first + ball2_copies * (look.colour % ball_colours);
    ModelDraw draw = ball2_draw(look);
    // kind 4 has no highlight: ball_tev_set_shell alone, in mode 2
    const ShellMode mode = kind == 4 ? ShellMode::clear : ShellMode::whole;
    const TextureId highlight = kind == 4 ? no_texture : models.highlight;
    const auto surface = [&](int copy) {
        return ball2_surface(scene, highlight, mode, ahead ? light_ahead : models.centres[copy], ahead, shell);
    };

    // the outside, then the inside without writing depth: the one put in last is drawn first
    draw.model = first + ball2_outsides[kind];
    draw.surface = surface(ball2_outsides[kind]);
    scene.models.push_back(draw);
    if (ball2_insides[kind] >= 0) {
        draw.model = first + ball2_insides[kind];
        draw.surface = surface(ball2_insides[kind]);
        draw.depth_write = false;
        scene.models.push_back(draw);
    }
}

float size_in_view(const Scene& scene, const Vec3& pos, float radius) {
    const float depth = -transform_point(scene.camera, pos).z;
    const float half_height = depth * std::tan(scene.fov_y * 3.14159265f / 360);
    return half_height > 0 ? radius / half_height : 0;
}

// decomp: draw_ball_hemispheres
void draw_ball(const BallModels& models, const BallLook& look, Scene& scene) {
    const Vec3 pos = {look.place.m[0][3], look.place.m[1][3], look.place.m[2][3]};
    const float seen = size_in_view(scene, pos, 0.5f * look.size);
    const int detail = seen > 0.1f ? 0 : seen > 0.05f ? 1 : 2;
    const BallColour& colour = models.colours[look.colour];

    ModelDraw draw;
    draw.transform = look.place;
    scale(draw.transform, {look.size, look.size, look.size});
    draw.colour = look.tint;
    draw.colour.a = (look.opacity * 0.5f + 0.5f) * look.tint.a;
    draw.add = look.glow;
    draw.sort = Sort::all;

    // The far side, the ring, then the near side over the monkey. Of things the same distance away
    // the last put in the list is drawn first, so they go in backward
    const int near_side[] = {colour.outside[detail], models.clear_outside[detail]};
    const int far_side[] = {colour.edge[detail], colour.inside[detail],
                            models.clear_inside[detail]};
    for (const int model : near_side) {
        draw.model = models.first + model;
        scene.models.push_back(draw);
    }
    draw.depth_write = false;
    for (const int model : far_side) {
        draw.model = models.first + model;
        scene.models.push_back(draw);
    }
}
