#include "view/minimap.hpp"

#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "render/sprite_frame.hpp"
#include "stage/stage.hpp"
#include "view/background.hpp"
#include "view/draw.hpp"
#include "view/stage_things.hpp"
#include "view/stage_view.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

// the round window's middle and the stage's focus in it, on the 640x480 screen (minimapInfo's
// unkC, unk10 and unk14, unk18 in parts of the screen)
static constexpr float circle_x = 640, circle_y = 448;
static constexpr float focus_x = 584, focus_y = 392;
static constexpr int open_size = 0x140;
// screen pixels for one unit one unit away: 240 / tan 30 degrees
static constexpr float pixels_per_unit = 415.692f;
static constexpr float ring_depth = 1.1f;
static constexpr float backing_depth = 0.2f; // nearer than everything; the original's is at 0.1

// a square in z 0, from -1 to 1, drawn only into the depth. decomp: minimap.c u_draw_some_quad
static Model backing_model() {
    Model model;
    model.name = "minimap_backing";
    model.radius = 1.5f;
    for (const float x : {-1.0f, 1.0f}) {
        for (const float y : {-1.0f, 1.0f}) {
            ModelVertex& v = model.vertices.emplace_back();
            v.position = {x, y, 0};
            v.normal = {0, 0, 1};
            v.colour[0] = v.colour[1] = v.colour[2] = v.colour[3] = 255;
        }
    }
    model.indices = {0, 1, 3, 0, 3, 2};
    ModelShape& shape = model.shapes.emplace_back();
    shape.index_count = 6;
    shape.cull = Cull::none;
    shape.lit = false;
    shape.fog = false;
    // only the depth: the colour under it stays
    shape.src = Factor::zero;
    shape.dst = Factor::one;
    return model;
}

// the arcade library's common models (common_p.lz): the hidden ball's mark, the ring and the base, and
// the black ball; game 1's ring is its own, game 2's is m_main.gma's
struct MinimapModelNumbers {
    const char* models;
    const char* pictures;
    std::size_t mark, ring, base, black_ball;
};
static constexpr MinimapModelNumbers numbers1 = {"test/init/common_p.lz", "test/init/common.lz", 0xB, 0xC, 0xD, 6};
static constexpr MinimapModelNumbers numbers2 = {"init/common_p.lz", "init/common.lz", 0, 1, 2, 0};

// decomp: ev_minimap_init; decomp2: ev_minimap_init
void load_minimap(Minimap& map, const Disc& disc, Renderer& renderer, bool one) {
    if (map.loaded) {
        return;
    }
    map.loaded = true;
    map.one = one;
    const MinimapModelNumbers& n = one ? numbers1 : numbers2;
    std::string error;
    std::vector<std::uint8_t> models, tpl;
    ModelSet naomi;
    const bool read = disc_read_lz(disc, n.models, models, error);
    if (read) { // MTEfcChangeAttribute*: the base blends; the ring and base go over whatever the depth
        change_naomi_meshes(models, n.mark, 4, 0x1BFFFFFF, 0x24000000);
        change_naomi_meshes(models, n.ring, 4, 0x1FFFFFFF, 0xE0000000);
        change_naomi_meshes(models, n.base, 0, 0xF8FFFFFF, 0x02000000);
        change_naomi_meshes(models, n.base, 4, 0x1FFFFFFF, 0xE0000000);
        change_naomi_meshes(models, n.base, 8, 0x90EFFFFF, 0x08000000);
    }
    if (read && disc_read_lz(disc, n.pictures, tpl, error) && load_naomi(models, tpl, naomi, error) &&
        naomi.models.size() > n.base) {
        for (ModelShape& shape : naomi.models[n.mark].shapes) {
            shape.translucent = true;
            shape.lit = shape.fog = false;
            shape.cull = Cull::none;
        }
        for (ModelShape& shape : naomi.models[n.base].shapes) {
            shape.fog = false;
            shape.cull = Cull::none;
        }
        const ModelId first = renderer_upload_models(renderer, naomi);
        if (first >= 0) {
            map.mark = first + static_cast<ModelId>(n.mark);
            map.base = first + static_cast<ModelId>(n.base);
            if (one) {
                map.ring = first + static_cast<ModelId>(n.ring);
                map.black_ball = first + static_cast<ModelId>(n.black_ball);
            }
        }
    }
    // game 2's frame round it: m_main.gma's model 0 (the main game's minigame GMA)
    std::vector<std::uint8_t> gma, gma_tpl;
    ModelSet main_set;
    if (!one && disc_read(disc, "init/m_main.gma", gma, error) && disc_read(disc, "init/m_main.tpl", gma_tpl, error) &&
        load_gma(gma, gma_tpl, main_set, error, 2) && !main_set.models.empty()) {
        main_set.models.resize(1);
        map.ring = renderer_upload_models(renderer, main_set);
    }
    ModelSet mask;
    mask.models.push_back(backing_model());
    map.mask = renderer_upload_models(renderer, mask);
}

// decomp2: minimap_set_state
static void set_state(Minimap& map, MinimapState state) {
    if (state == MinimapState::still) {
        map.size = open_size;
    }
    if (state == MinimapState::opening && map.size == 0) {
        map.seed = map.seed * 1103515245u + 12345u;
        map.spin_speed = static_cast<std::int16_t>(((map.seed >> 16) & 0x3FF) + 0x200);
    }
    if (map.state == MinimapState::closed) {
        map.focus = {0, 0, 0};
    }
    map.state = state;
}

// decomp2: minimap_set_state(MINIMAP_STATE_4): the state stays, the map is shut and zoomed back
static void reset(Minimap& map) {
    map.size = 0;
    map.bubble = 0;
    map.zoom = 0;
    map.scale = 0.265f;
    if (map.state == MinimapState::closed) {
        map.focus = {0, 0, 0};
    }
}

// the stage's middle and reach across. decomp: compute_stage_xz_bounds
static void stage_bounds(Minimap& map, const StageView& view, const Stage& stage, const World& world) {
    Vec3 low = {0, 0, 0}, high = {0, 0, 0};
    struct Ball {
        Vec3 at;
        float radius;
    };
    std::vector<Ball> balls;
    for (std::size_t i = 0; i < stage.groups.size() && i < world.groups.size(); ++i) {
        for (const StageModel& model : stage.groups[i].models) {
            const PlaceModel found = find_model(view, model.name);
            const bool left_out = map.one ? (model.flags & 3) != 1 : (model.flags & 3) == 2 || (model.flags & 8);
            if (left_out || found.id < 0) {
                continue;
            }
            const Vec3 at = transform_point(world.groups[i].transform, found.centre);
            const float r = found.radius;
            low = {std::min(low.x, at.x - r), std::min(low.y, at.y - r), std::min(low.z, at.z - r)};
            high = {std::max(high.x, at.x + r), std::max(high.y, at.y + r), std::max(high.z, at.z + r)};
            balls.push_back({at, r});
        }
    }
    map.bounds_centre = (low + high) * 0.5f;
    float reach = 0;
    for (const Ball& ball : balls) {
        const float dx = map.bounds_centre.x - ball.at.x, dz = map.bounds_centre.z - ball.at.z;
        reach = std::max(reach, ball.radius + std::sqrt(dx * dx + dz * dz));
    }
    map.bounds_radius = reach > 0 ? reach * 0.75f : 1;
    map.bounded = !balls.empty(); // or the stage's models aren't in yet
}

// towards `to`: up by a 15th a step, down by a 30th
static float approach(float value, float to) {
    if (value < to) {
        return std::min(value + 1.0f / 15, to);
    }
    return std::max(value - 1.0f / 30, to);
}

// decomp2: ev_minimap_main, and the calls game.c makes (READY at 120 opens it, a goal, fall or time
// over closes it, A zooms it)
void step_minimap(Minimap& map, const StageView& view, const Stage& stage, const World& world, int player,
                  bool ended, bool accept, MinimapOpens opens) {
    const bool howto = opens == MinimapOpens::howto;
    map.last = map.now;
    const Ball* ball = lead_ball(world, player);
    if (!ball) {
        return;
    }
    // a new floor, or a retry, or the how-to's world or out of it
    if (howto != map.howto) {
        map.howto = howto;
        map.state = MinimapState::closed;
        map.bounded = false;
        map.tries = 0xFFFFFFFF;
    }
    if (world.starts != map.starts || world.run.tries != map.tries) {
        map.bounded = map.bounded && world.starts == map.starts;
        map.starts = world.starts;
        map.tries = world.run.tries;
        reset(map);
        map.opened = false;
    }
    if (!map.bounded) {
        stage_bounds(map, view, stage, world);
    }
    // decomp: submode_adv_info_init_func's minimap_set_state(MINIMAP_STATE_OPEN)
    const bool ready = world.phase == StagePhase::ready && world.ready_steps <= 120;
    if (!map.opened && !ended && (opens != MinimapOpens::ready || ready)) {
        set_state(map, MinimapState::opening);
        map.opened = true;
    }
    if (ended && !map.ended) {
        set_state(map, MinimapState::closing);
    }
    map.ended = ended;
    const bool pressed = accept && !map.held;
    map.held = accept;
    if (pressed && !ended && map.state != MinimapState::closed) { // decomp2: minimap_zoom
        map.zoom = (map.zoom + 1) % 3;
    }

    switch (map.state) {
    case MinimapState::closed:
        map.now = {0, 0x1000, static_cast<float>(map.spin), map.scale, map.focus, map.items, map.bubble};
        return;
    case MinimapState::closing:
        map.size -= 6;
        map.spin_speed = static_cast<std::int16_t>(map.spin_speed - 71);
        if (map.size < 0) {
            map.state = MinimapState::closed;
            map.size = 0;
        }
        break;
    case MinimapState::still:
        map.spin_speed = static_cast<std::int16_t>(map.spin_speed - (map.spin_speed >> 4));
        break;
    case MinimapState::opening:
        map.size += 8;
        map.spin_speed = static_cast<std::int16_t>(map.spin_speed + 33);
        if (map.size > open_size) {
            map.state = MinimapState::still;
            map.size = open_size;
        }
        break;
    }
    const int pitch = map.size * 0x3000 / open_size + 0x1000;
    map.spin = static_cast<std::int16_t>(map.spin + map.spin_speed);
    const float reach = map.bounds_radius;
    float scale = 0;
    Vec3 target = ball->pos;
    switch (map.zoom) {
    case 0:
        if (map.one) { // decomp: ev_minimap_main
            scale = reach > 18 ? 0.14722222f : 2.65f / reach;
        } else {
            scale = reach > 48 ? 0.055208333f : 2.65f / reach;
        }
        map.bubble_to = 0;
        map.items_to = map.one ? 0.6f : 0.4f;
        break;
    case 1:
        target = {map.bounds_centre.x, ball->pos.y, map.bounds_centre.z};
        scale = 1.325f / reach;
        map.bubble_to = 1;
        map.items_to = 0;
        break;
    default:
        if (map.one) {
            scale = reach > 18 ? 0.29444444f : 5.3f / reach;
        } else {
            scale = reach > 24 ? 0.22083333f : 5.3f / reach;
        }
        map.bubble_to = 0;
        map.items_to = 0.6f;
        break;
    }
    map.scale += (scale - map.scale) * 0.1f;
    map.focus = map.focus + (target - map.focus) * 0.1f;
    map.bubble = approach(map.bubble, map.bubble_to);
    map.items = approach(map.items, map.items_to);
    map.now = {static_cast<float>(map.size), static_cast<float>(pitch), static_cast<float>(map.spin), map.scale,
               map.focus, map.items, map.bubble};
    if (map.last.size == 0 && map.now.size > 0) {
        map.last = map.now; // opening from nothing: nothing to blend from
        map.last.size = 0;
    }
}

static float blend_angle(float from, float to, float part) {
    float d = to - from;
    if (d > 32768) {
        d -= 65536;
    } else if (d < -32768) {
        d += 65536;
    }
    return from + d * part;
}

static MinimapLook blend(const MinimapLook& a, const MinimapLook& b, float part) {
    MinimapLook out;
    out.size = a.size + (b.size - a.size) * part;
    out.pitch = a.pitch + (b.pitch - a.pitch) * part;
    out.spin = blend_angle(a.spin, b.spin, part);
    out.scale = a.scale + (b.scale - a.scale) * part;
    out.focus = a.focus + (b.focus - a.focus) * part;
    out.items = a.items + (b.items - a.items) * part;
    out.bubble = a.bubble + (b.bubble - a.bubble) * part;
    return out;
}

// a flat model in the map's camera, at a point of the 640x480 screen `depth` away, turned and sized
static Mtx on_screen(float x, float y, float depth, float spin, float size) {
    Mtx m = translation({(x - focus_x) / pixels_per_unit * depth, -(y - focus_y) / pixels_per_unit * depth, -depth});
    rotate_z(m, static_cast<int>(spin));
    scale(m, {size, size, size});
    return m;
}

void add_minimap_sprite(Scene& map, TextureId texture, float x, float y, float depth, float width, float height,
                        float turn, Colour colour) {
    Quad& quad = map.quads.emplace_back();
    quad.texture = texture;
    quad.colour = colour;
    quad.blend = SpriteBlend::alpha;
    const float per = depth / pixels_per_unit;
    const Vec3 middle = {(x - focus_x) * per, -(y - focus_y) * per, -depth};
    const float c = std::cos(turn / 57.29578f), s = std::sin(turn / 57.29578f);
    const float hx = width / 2 * per, hy = height / 2 * per;
    // from the picture's top left round
    const float corners[4][2] = {{-hx, hy}, {hx, hy}, {hx, -hy}, {-hx, -hy}};
    for (int i = 0; i < 4; ++i) {
        const float cx = corners[i][0], cy = corners[i][1];
        quad.corners[i] = middle + Vec3{cx * c - cy * s, cx * s + cy * c, 0};
    }
}

// the depth-only square over a box of the 640x480 screen, `depth` away
static Mtx screen_box(float x0, float y0, float x1, float y1, float depth) {
    const float per = depth / pixels_per_unit;
    Mtx m = translation({((x0 + x1) / 2 - focus_x) * per, -((y0 + y1) / 2 - focus_y) * per, -depth});
    scale(m, {(x1 - x0) / 2 * per, (y1 - y0) / 2 * per, 1});
    return m;
}

// decomp2: minimap_draw
bool draw_minimap(Minimap& map, const StageThings& things, const Stage& stage, const World& last,
                  const World& world, int player, float part, float aspect, float zoom, float hud_width,
                  const Scene& under, Scene& out) {
    map.face.shown = false;
    map.face.scene = -1;
    const MinimapLook look = blend(map.last, map.now, part);
    const Ball* ball = lead_ball(world, player);
    const Ball* ball_before = lead_ball(last, player);
    if (!map.loaded || map.base < 0 || look.size < 1 || !ball || !ball_before || player < 0 ||
        player >= max_players) {
        return false;
    }
    // the square the stage shows in and, round it, as far as the ring reaches (its models reach 1 from
    // their middle: the ring and base are drawn on the whole screen), cut by the screen's edges, grown
    // with the HUD about the bottom right
    const float half = look.size / 2;
    const float lift = map.howto ? 24 : 0; // the how-to's circle and focus (someY, unk10)
    const float ring_size = 0.462f * look.size / open_size;
    const float outer = std::max(half, ring_size / ring_depth * pixels_per_unit) + 1;
    const auto grown_x = [&](float x) { return 640 + (x - 640) * zoom; };
    const auto grown_y = [&](float y) { return 480 + (y - 480) * zoom; };
    // the screen's right edge is the circle's middle: it keeps to the window's (anchor 1), and with HUD
    // WIDTH under 100 the map is cut by the window's edge, not the moved screen's
    const float width = aspect * under.rect[2] / under.rect[3] * 1000;
    const SpriteFrame frame = sprite_frame(static_cast<int>(width), 1000);
    const float moved = anchor_shift(1, frame.spread, hud_width);
    const float left = grown_x(circle_x - outer), top = grown_y(circle_y - lift - outer);
    const float right = 640 + frame.spread - moved;
    const float bottom = grown_y(std::min(circle_y - lift + outer, 480.0f));
    if (right - left < 1 || bottom - top < 1) {
        return false;
    }
    out.rect[0] = under.rect[0] + (frame.x + (left + moved) * frame.scale) / width * under.rect[2];
    out.rect[1] = under.rect[1] + (frame.y + (top + frame.spread_y) * frame.scale) / 1000 * under.rect[3]; // the bottom edge
    out.rect[2] = (right - left) * frame.scale / width * under.rect[2];
    out.rect[3] = (bottom - top) * frame.scale / 1000 * under.rect[3];
    const float per_unit = pixels_per_unit * zoom;
    out.fov_y = 2 * std::atan((bottom - top) / 2 / per_unit) * 57.29578f;
    out.shift[0] = (grown_x(focus_x) - (left + right) / 2) / ((right - left) / 2);
    out.shift[1] = (grown_y(focus_y - lift) - (top + bottom) / 2) / ((bottom - top) / 2);
    out.clear = false;
    out.camera = identity();
    out.ambient = under.ambient;

    // the map's camera: over the focus, leaning back as it opens, turned as the player's camera is and
    // leaning with the stage
    const Player& now_player = world.players[static_cast<std::size_t>(player)];
    const Player& last_player = last.players[static_cast<std::size_t>(player)];
    const float yaw = blend_angle(static_cast<float>(last_player.camera.rot.y),
                                  static_cast<float>(now_player.camera.rot.y), part);
    const auto lean = [&](Angle a, Angle b) {
        return static_cast<int>((static_cast<float>(a) + (static_cast<float>(b) - static_cast<float>(a)) * part) * 0.6f);
    };
    Mtx camera = translation({0, 0, -10});
    rotate_x(camera, static_cast<int>(look.pitch));
    rotate_y(camera, -static_cast<int>(yaw));
    rotate_x(camera, lean(last_player.tilt_x, now_player.tilt_x));
    rotate_z(camera, lean(last_player.tilt_z, now_player.tilt_z));
    scale(camera, {look.scale, look.scale, look.scale});
    translate(camera, -look.focus);
    // the stage's lights, in the map's space; a point light reaches as far on it (u_minimap_light_ref_dist_scale)
    out.lights = under.lights;
    for (Light& light : out.lights) {
        if (light.point) {
            light.direction = transform_point(camera, light.direction);
            light.falloff[1] /= look.scale;
            light.falloff[2] /= look.scale * look.scale;
            light.spot_direction = transform_vector(camera, light.spot_direction);
        } else {
            light.direction = transform_vector(camera, light.direction) * (1 / look.scale);
        }
    }

    // a near square's depth over it all, then the base far back and the ring in front, both whatever
    // the depth: what follows shows only through the base and not over the ring (the base and ring as
    // ev_minimap_init changes them: the base darkens what is under it, as many times its colour)
    const float base_size = 415.0f * look.size / open_size;
    const auto cover = [&](float x0, float y0, float x1, float y1) {
        ModelDraw& backing = add_model(out, map.mask, screen_box(x0, y0, x1, y1, backing_depth), Sort::none);
        backing.fog = false;
        backing.depth_always = true;
    };
    cover(circle_x - outer, circle_y - outer, circle_x + outer, circle_y + outer);
    // light group 1 for both, the stage's first light as the player's eye sees it
    std::uint32_t group1 = 0xFFFFFFFF;
    if (!under.lights.empty() && out.lights.size() < static_cast<std::size_t>(max_lights)) {
        Light light = under.lights[0];
        if (light.point) {
            light.direction = transform_point(under.camera, light.direction);
            light.spot_direction = transform_vector(under.camera, light.spot_direction);
        } else {
            light.direction = transform_vector(under.camera, light.direction);
        }
        out.lights.push_back(light);
        group1 = 1u << (out.lights.size() - 1);
    }
    ModelDraw& base = add_model(out, map.base, on_screen(circle_x, circle_y, 1000, look.spin, base_size), Sort::none);
    base.fog = false;
    base.depth_always = true;
    base.light_mask = group1;
    if (map.ring >= 0) {
        ModelDraw& ring = add_model(out, map.ring,
                                    on_screen(circle_x, circle_y, ring_depth, look.spin, ring_size),
                                    Sort::none);
        ring.fog = false;
        ring.depth_always = true;
        ring.light_mask = group1;
    }
    // the near depth again round the square: the stage shows in it alone (the original's viewport)
    cover(circle_x - outer, circle_y - outer, circle_x - half, circle_y + outer);
    cover(circle_x + half, circle_y - outer, circle_x + outer, circle_y + outer);
    cover(circle_x - half, circle_y - outer, circle_x + half, circle_y - half);
    cover(circle_x - half, circle_y + half, circle_x + half, circle_y + outer);
    // the stage, its things and the bananas
    const auto copy = [&](std::size_t from, std::size_t to, bool things_too) {
        for (std::size_t m = from; m < to && m < under.models.size(); ++m) {
            ModelDraw draw = under.models[m];
            if (draw.first_bone >= 0) {
                continue;
            }
            if (things_too) {
                bool banana = false;
                for (const BananaModel& one : things.bananas) {
                    banana = banana || draw.model == one.model;
                }
                for (const BananaModel& one : things.bunches) {
                    banana = banana || draw.model == one.model;
                }
                if (banana) {
                    continue;
                }
            }
            draw.transform = multiply(camera, draw.transform);
            draw.surface = -1;
            draw.shadows = false;
            draw.fog = false;
            out.models.push_back(draw);
        }
    };
    copy(map.stage_from, map.stage_to, false);
    copy(map.things_from, map.things_to, true);
    if (look.items > 0) {
        draw_map_bananas(things, stage, last, world, part, camera, look.items, out);
    }
    const Vec3 ball_pos = ball_before->pos + (ball->pos - ball_before->pos) * part;
    const Vec3 seen = transform_point(camera, ball_pos);
    // the ball's mark, spinning, once it's open
    if (map.size == open_size && map.mark >= 0) {
        Mtx m = translation(seen + Vec3{0, 0, 0.5f * look.scale});
        rotate_z(m, static_cast<int>((static_cast<float>(world.tick) + part) * 384) & 0xFFFF);
        scale(m, {2 * look.scale, 2 * look.scale, 2 * look.scale});
        ModelDraw& mark = add_model(out, map.mark, m, Sort::translucent);
        mark.fog = false;
        mark.depth_write = false;
        mark.depth_behind = true; // GX_GEQUAL: only where the stage hides the ball
    }
    // the whole stage's: a black ball where the ball is, the face in a bubble beside it
    // (game 1's is the arcade library's BALL_BLK, game 2's common.gma's ball made black)
    const ModelId black_ball = map.one ? map.black_ball : things.common2 >= 0 ? things.common2 + 30 : -1;
    if (look.bubble > 0 && black_ball >= 0) {
        Mtx m = multiply(camera, translation(ball_pos));
        scale(m, {1.25f * look.bubble, 1.25f * look.bubble, 1.25f * look.bubble});
        ModelDraw& black = add_model(out, black_ball, m, Sort::translucent);
        if (!map.one) {
            black.colour = {0, 0, 0, 1};
        }
        black.fog = false;
    }

    // the face, for the HUD: where the ball is on the map (u_math_unk16), moved off it into the bubble
    if (seen.z < -0.01f) {
        float nx = seen.x / -seen.z / (0.57735026f * 4 / 3), ny = seen.y / -seen.z / 0.57735026f;
        MinimapFace& face = map.face;
        face.bubble = 0;
        if (look.bubble > 0) {
            float ox = -ny - 0.5f * nx, oy = nx - 0.5f * ny;
            if (ox == 0 && oy == 0) {
                oy = 1;
            }
            const float length = std::sqrt(ox * ox + oy * oy);
            ox /= length;
            oy /= length;
            face.bubble_turn = std::atan2(oy, 4.0f / 3 * ox) * 57.29578f + 90;
            nx += ox * 0.1125f * look.bubble;
            ny += oy * 0.1125f * look.bubble;
            face.bubble = look.bubble;
            face.bubble_x = focus_x + 320 * nx;
            face.bubble_y = focus_y - 240 * ny;
            nx += ox * 0.025f * look.bubble;
            ny += oy * 0.025f * look.bubble;
        }
        face.x = focus_x + 320 * nx;
        face.y = focus_y - 240 * ny;
        face.depth = look.bubble > 0 ? 1.5f : -seen.z - 0.5f;
        face.alpha = std::max((look.size - 160) / 160, 0.0f);
        face.prompt = world.phase == StagePhase::ready && !map.howto ? face.alpha : 0;
        face.shown = true;
        face.one = map.one;
    }
    return true;
}
