// Story's stage board in 3D. decomp2: scen_disp.c sprite_story_stage_select_disp,
// sprite_clear_floors_tick, sprite_clear_floors_disp, sprite_decoration_bar_disp,
// sprite_scen_stagesel_stage_name_disp; ball_draw.c
#include "screens/story_board.hpp"

#include "math/mtx.hpp"
#include "render/renderer.hpp"
#include "render/sprite_frame.hpp"
#include "screens/story_pictures.hpp"
#include "screens/text.hpp"
#include "screens/ui.hpp"
#include "world/course2.hpp"

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <bit>
#include <cmath>

// bmp_stm2.tpl's pictures
enum : int { stm_link_lit = 1, stm_link = 2, stm_bar = 3, stm_disc = 5, stm_socket = 6, stm_shadow = 7, stm_board = 8 };

static constexpr float board_x = 182, board_y = 239;
static constexpr float floors_x = 268, floors_y = 340, floors_step = 36;
static constexpr float name_x = 430, name_y = 307, name_most = 300;
static constexpr int title_in_steps = 60; // decomp2: the world title's slide, before the name types in

// a picture on a square, so that it can lie under 3D
static Model flat_square(int texture) {
    Model model;
    model.name = "square";
    model.radius = 0.71f;
    static constexpr float corners[4][2] = {{-0.5f, 0.5f}, {0.5f, 0.5f}, {0.5f, -0.5f}, {-0.5f, -0.5f}};
    for (const auto& corner : corners) {
        ModelVertex vertex{};
        vertex.position = {corner[0], corner[1], 0};
        vertex.normal = {0, 0, 1};
        std::fill(std::begin(vertex.colour), std::end(vertex.colour), std::uint8_t{255});
        vertex.uv[0][0] = corner[0] + 0.5f;
        vertex.uv[0][1] = 0.5f - corner[1];
        model.vertices.push_back(vertex);
    }
    model.indices = {0, 2, 1, 0, 3, 2};
    ModelShape& shape = model.shapes.emplace_back();
    shape.index_count = 6;
    shape.cull = Cull::none;
    shape.translucent = true;
    shape.lit = false;
    shape.fog = false;
    shape.own_colours = true;
    shape.layer_count = 1;
    ModelLayer& layer = shape.layers[0];
    layer.texture = texture;
    layer.wrap_u = layer.wrap_v = Wrap::clamp;
    layer.mips = false;
    layer.scrolls = false;
    return model;
}

static void load_models(StoryBoard& board, Canvas& canvas) {
    board.tried = true;
    std::vector<std::uint8_t> file;
    std::vector<Texture> textures;
    std::string error;
    if (disc_read(canvas.disc2, "bmp/bmp_stm2.tpl", file, error) && load_tpl(file, textures, error)) {
        ModelSet set;
        for (std::size_t i = 0; i < textures.size(); ++i) {
            set.models.push_back(flat_square(static_cast<int>(i)));
            board.picture_sizes.push_back({static_cast<float>(textures[i].width), static_cast<float>(textures[i].height)});
        }
        set.textures = std::move(textures);
        board.pictures = renderer_upload_models(canvas.renderer, set);
    } else {
        SDL_Log("story board: bmp_stm2.tpl: %s", error.c_str());
    }

    load_ball2_models(canvas.disc2, canvas.renderer, board.balls);
}

static Angle add(Angle a, int b) {
    return static_cast<Angle>(a + b);
}

int story_leave_steps(const World& world) {
    if (world.screen != Screen::menu || world.menu.page != MenuPage::story_stages || world.menu.accept_steps == 0) {
        return -1;
    }
    return story_pick_steps - world.menu.accept_steps;
}

// decomp2: g_related_to_loading_story_stageselect, g_handle_story_clear_stage_balls,
// g_draw_story_stage_preview_ball, g_animate_story_select_sprites
// the board's spins and throws come from the World's story, the same on every machine
static std::uint32_t board_seed(const World& world) {
    const int at = world.story_world;
    return 0x2002u + static_cast<std::uint32_t>(at) * 0x10000u + world.story_done[static_cast<std::size_t>(at)] +
           world.starts * 0x100000u;
}

static void start_board(StoryBoard& board, const World& world) {
    const int at = world.story_world;
    board.open = true;
    board.world = at;
    board.seed = board_seed(world);
    board.random = board.seed;
    board.pending = 0;
    board.typed = 0;
    board.title_state = 1;
    board.title_timer = title_in_steps;
    board.title_offset = board.last_title_offset = 8.0f * title_in_steps;
    board.name_alpha = board.last_name_alpha = 1;
    board.fade_started = false;
    const std::uint16_t done = world.story_done[static_cast<std::size_t>(at)];
    board.beaten_count = std::popcount(done);
    for (int i = 0; i < story_stages; ++i) {
        board.beaten[i] = (done >> i & 1) != 0;
        BoardBall& ball = board.board[static_cast<std::size_t>(i)];
        ball = {};
        ball.rot_x = static_cast<Angle>(static_cast<int>(story_random(board) * 0x7FFF) - 0x7FFF);
        ball.rot_y = static_cast<Angle>(static_cast<int>(story_random(board) * 0x7FFF) - 0x7FFF);
        ball.rot_z = static_cast<Angle>(static_cast<int>(story_random(board) * 0x7FFF) - 0x7FFF);
        RowBall& row = board.row[static_cast<std::size_t>(i)];
        row = {};
        row.colour = i < board.beaten_count ? world.story_order[static_cast<std::size_t>(at * story_stages + i)] % 10 : -1;
        row.delay = title_in_steps + i * 8;
    }
    board.last_board = board.board;
    board.last_row = board.row;

    // thrown from the middle to land where it rests in 60 steps
    BoardThrow& toss = board.toss;
    toss = {};
    toss.timer = title_in_steps;
    toss.vx = 16 * (1 + 0.5f * story_random(board));
    toss.vy = 48 * (story_random(board) - 0.5f);
    const float t = static_cast<float>(toss.timer);
    toss.ax = 2 * ((board_x - toss.x) - toss.vx * t) / (t * t);
    toss.ay = 2 * ((board_y - toss.y) - toss.vy * t) / (t * t);
    toss.rot_vel = static_cast<Angle>(2560 * (1 + 0.2f * story_random(board)));
    if (story_random(board) < 0.2f) {
        toss.rot_vel = static_cast<Angle>(-toss.rot_vel);
    }
    const int cursor = std::clamp<int>(world.menu.cursor, 0, story_stages - 1);
    toss.ape_x = story_places[cursor][0];
    toss.ape_y = story_places[cursor][1];
    board.last_toss = toss;
    start_story_preview(board, world);
}

// decomp2: sprite_story_stage_select_tick
static void step_toss(StoryBoard& board, int cursor, bool picked) {
    BoardThrow& toss = board.toss;
    switch (toss.state) {
    case 1:
        toss.state = 2;
        board.sounds.push_back(0x318);
        [[fallthrough]];
    case 2:
        toss.rot = static_cast<Angle>(toss.timer * toss.rot_vel);
        toss.bar_slide = 640.0f * static_cast<float>(toss.timer) / 30;
        toss.vx += toss.ax;
        toss.vy += toss.ay;
        toss.x += toss.vx;
        toss.y += toss.vy;
        toss.timer -= 1;
        if (toss.timer <= 0) {
            toss.state = 3;
            toss.x = board_x;
            toss.y = board_y;
        }
        break;
    case 3: {
        // landed: the spin bounces back and every ball is knocked spinning
        toss.state = 4;
        toss.riding = true;
        toss.rot = 0;
        toss.rot_vel = static_cast<Angle>(-0.6f * static_cast<float>(toss.rot_vel));
        toss.settle_up = toss.rot_vel < 0;
        toss.bar_slide = 0;
        toss.x = board_x;
        toss.y = board_y;
        const float spin = 8.0f * static_cast<float>(toss.rot_vel);
        for (BoardBall& ball : board.board) {
            ball.spin_x = add(ball.spin_x, static_cast<Angle>(spin * (story_random(board) - 0.5f)));
            ball.spin_y = add(ball.spin_y, static_cast<Angle>(spin * (story_random(board) - 0.5f)));
            ball.spin_z = add(ball.spin_z, static_cast<Angle>(spin * (story_random(board) - 0.5f)));
        }
    }
        [[fallthrough]];
    case 4:
        // rocks to rest about upright, losing some each time it passes
        if (toss.settle_up) {
            toss.rot_vel = static_cast<Angle>(0.98f * static_cast<float>(toss.rot_vel));
            toss.rot_vel = add(toss.rot_vel, 0x60);
            toss.rot = add(toss.rot, toss.rot_vel);
            if (toss.rot > 0) {
                toss.rot = 0;
                if (toss.rot_vel > 0) {
                    toss.rot_vel = static_cast<Angle>(-0.7f * static_cast<float>(toss.rot_vel));
                }
            }
        } else {
            toss.rot_vel = add(toss.rot_vel, -0x60);
            toss.rot = add(toss.rot, toss.rot_vel);
            if (toss.rot <= 0) {
                toss.rot = 0;
                if (toss.rot_vel < 0) {
                    toss.rot_vel = static_cast<Angle>(-0.7f * static_cast<float>(toss.rot_vel));
                }
            }
        }
        if (picked) {
            toss.state = 5;
        }
        break;
    case 5:
        // thrown off, up and to the left, spinning
        toss.state = 6;
        toss.riding = false;
        toss.rot_vel = add(toss.rot_vel, static_cast<Angle>(2048 * (1 + story_random(board))));
        toss.vx = -8 * (1 + story_random(board));
        toss.vy = -8 * (1 + story_random(board));
        [[fallthrough]];
    case 6:
        toss.vx *= 0.98f;
        toss.vy *= 0.98f;
        toss.vy += 0.8f;
        toss.x += toss.vx;
        toss.y += toss.vy;
        toss.rot_vel = static_cast<Angle>(0.98f * static_cast<float>(toss.rot_vel));
        toss.rot = add(toss.rot, toss.rot_vel);
        toss.bar_slide += 21.333334f;
        break;
    default:
        break;
    }
    if (toss.scale < 1) {
        toss.scale = std::min(toss.scale + 0.05f * (1.05f - toss.scale), 1.0f);
    }

    // the cursor's ball spins up, the others down; the landing's knock dies away. The original keeps
    // only the low byte of the knock's y and z (an extsb)
    for (int i = 0; i < story_stages; ++i) {
        BoardBall& ball = board.board[static_cast<std::size_t>(i)];
        ball.spin_y = static_cast<std::int8_t>(static_cast<int>(0.98f * static_cast<float>(ball.spin_y)));
        ball.spin_z = static_cast<std::int8_t>(static_cast<int>(0.98f * static_cast<float>(ball.spin_z)));
        ball.spin_x = i == cursor ? add(ball.spin_x, static_cast<Angle>(0.15f * static_cast<float>(4096 - ball.spin_x)))
                                  : static_cast<Angle>(0.96f * static_cast<float>(ball.spin_x));
        ball.rot_x = add(ball.rot_x, ball.spin_x);
        ball.rot_y = add(ball.rot_y, ball.spin_y);
        ball.rot_z = add(ball.rot_z, ball.spin_z);
    }

    // the ape glides to the cursor's stage and takes its pose there (the "dancing monkey")
    static constexpr int poses[5] = {0, 2, 4, 6, 8}; // decomp2: ape_story_select_anim_table
    toss.ape_x += 0.3f * (story_places[cursor][0] - toss.ape_x);
    toss.ape_y += 0.3f * (story_places[cursor][1] - toss.ape_y);
    step_show_ape2(board.ape, 0, 7, poses[cursor % 5]);
}

// decomp2: g_sprite_world_info_tick
static void step_title(StoryBoard& board, bool picked) {
    switch (board.title_state) {
    case 1:
    case 2:
        board.title_state = 2;
        board.title_offset = 8.0f * static_cast<float>(board.title_timer);
        board.title_timer -= 1;
        if (board.title_timer <= 0) {
            board.title_state = 3;
        }
        break;
    case 3:
    case 4:
        board.title_state = 4;
        board.title_offset = 0;
        if (picked) {
            board.title_state = 5;
        }
        break;
    case 5:
    case 6:
        board.title_state = 6;
        board.title_offset += 8;
        break;
    default:
        break;
    }
}

static void step_board(StoryBoard& board, Canvas& canvas, const World& world) {
    board.last_preview = board.preview;
    board.last_board = board.board;
    board.last_row = board.row;
    board.last_toss = board.toss;
    board.last_title_offset = board.title_offset;
    board.last_name_alpha = board.name_alpha;
    board.steps += 1;
    const int at = world.story_world;
    const int item = world.menu.cursor;
    const bool picked = story_leave_steps(world) >= 0;

    // the stage under the cursor, read off the frame; a beaten one isn't shown
    const int floor = at * story_stages + item + 1;
    const int stage = static_cast<int>(course_floors(Course::story)[static_cast<std::size_t>(floor - 1)].stage);
    const bool beaten = (world.story_done[static_cast<std::size_t>(at)] >> item & 1) != 0;
    const bool ready = step_story_stages(board, canvas, beaten ? -1 : stage);
    if (ready) {
        step_story_stage_motion(board, stage);
    }
    step_story_preview(board, world, ready);
    step_toss(board, item, picked);
    step_title(board, picked);

    // the row's balls pop in one after another. decomp2: sprite_clear_floors_tick
    for (int i = 0; i < board.beaten_count; ++i) {
        RowBall& ball = board.row[static_cast<std::size_t>(i)];
        if (ball.delay > 0) {
            ball.delay -= 1;
            ball.scale = ball.delay == 0 ? 1.5f : ball.scale;
        } else {
            ball.scale += 0.05f * (1 - ball.scale);
        }
        ball.rot_x = add(ball.rot_x, 0x100);
        ball.rot_y = add(ball.rot_y, 0x900);
    }

    // the name types in once the title is down, again for each stage, never for a beaten one; it
    // fades once a stage is picked. decomp2: sprite_scen_stagesel_stage_name_tick
    if ((picked || board.title_offset == 0) && board.typed < 600) {
        board.typed += 1;
    }
    if (item != board.last_preview.item || beaten) {
        board.typed = 0;
    }
    if (picked) {
        board.name_alpha -= 0.2f * board.name_alpha;
    }
}

// the board is drawn on the screen's 640x480 as pictures are, far off through a long lens
static constexpr float flat_away = 20, flat_lens = 10;

struct Flat {
    Scene* scene;
    float unit; // per screen pixel at flat_away
};

static Flat add_flat(Canvas& canvas) {
    Scene& scene = canvas.frame.scenes.emplace_back();
    std::copy(std::begin(canvas.rect), std::end(canvas.rect), scene.rect);
    scene.camera = identity();
    scene.fov_y = flat_lens;
    scene.clear = false;
    scene.ambient = {0.35f, 0.35f, 0.35f, 1};
    // decomp2: light group 8, white, and as bright as g_set_light_color_maybe has it
    Light& light = scene.lights.emplace_back();
    Mtx shine = identity();
    rotate_y(shine, 0x6000);
    rotate_x(shine, 0x2000);
    light.direction = transform_vector(shine, {0, 0, 1});
    light.colour = {0.8f, 0.8f, 0.8f, 1};
    const SpriteFrame frame = sprite_frame(static_cast<int>(canvas.rect[2] * static_cast<float>(canvas.renderer.width)),
                                           static_cast<int>(canvas.rect[3] * static_cast<float>(canvas.renderer.height)));
    const float tall = canvas.rect[3] * static_cast<float>(canvas.renderer.height) / frame.scale;
    return {&scene, 2 * flat_away * std::tan(flat_lens * 3.14159265f / 360) / tall};
}

static Vec3 flat_at(const Canvas& canvas, const Flat& flat, float x, float y) {
    return {(zoomed_x(canvas, x) - 320) * flat.unit, (240 - zoomed_y(canvas, y) - canvas.shift_y) * flat.unit,
            -flat_away};
}

// later is further back: drawn first
static void put_picture(const StoryBoard& board, const Canvas& canvas, const Flat& flat, int picture, float x,
                        float y, float size, float turn, Colour colour, float later) {
    if (board.pictures < 0 || picture >= static_cast<int>(board.picture_sizes.size())) {
        return;
    }
    Mtx place = translation(flat_at(canvas, flat, x, y));
    rotate_z(place, static_cast<int>(turn * 65536 / 360));
    const float grow = size * flat.unit * canvas.zoom;
    const auto& pixels = board.picture_sizes[static_cast<std::size_t>(picture)];
    scale(place, {pixels[0] * grow, pixels[1] * grow, 1});
    ModelDraw& draw = flat.scene->models.emplace_back();
    draw.model = board.pictures + picture;
    draw.transform = place;
    draw.colour = colour;
    draw.sort = Sort::all;
    draw.sort_offset = later;
    draw.depth_write = false;
    draw.fog = false;
}

static Angle blend_angle(Angle from, Angle to, float part) {
    return static_cast<Angle>(from + static_cast<int>(static_cast<float>(static_cast<Angle>(to - from)) * part));
}

// the draws put in since `from`: drawn without fog, `nearer` drawn over the board's pictures
static void ball_draws(const Flat& flat, std::size_t from, int nearer) {
    for (std::size_t m = from; m < flat.scene->models.size(); ++m) {
        flat.scene->models[m].fog = false;
        flat.scene->models[m].sort_offset = nearer;
    }
}

// the board's place on the screen, between the last two steps. decomp2: the mtxA of
// sprite_story_stage_select_disp: translate to the board, turn, scale, from (182, 239)
struct BoardPlace {
    float x, y, scale;
    Angle rot;
    float cosine, sine;
};

static BoardPlace board_place(const StoryBoard& board, float part) {
    const BoardThrow& now = board.toss;
    const BoardThrow& last = board.last_toss;
    BoardPlace place;
    place.x = last.x + (now.x - last.x) * part;
    place.y = last.y + (now.y - last.y) * part;
    place.scale = last.scale + (now.scale - last.scale) * part;
    place.rot = blend_angle(last.rot, now.rot, part);
    const float radians = static_cast<float>(place.rot) * 3.14159265f / 32768;
    place.cosine = std::cos(radians);
    place.sine = std::sin(radians);
    return place;
}

// a point of the board (as it rests) to the screen: turned by -rot in the screen's y-down space
static std::array<float, 2> on_board(const BoardPlace& place, float x, float y) {
    const float dx = (x - board_x) * place.scale, dy = (y - board_y) * place.scale;
    return {place.x + dx * place.cosine + dy * place.sine, place.y - dx * place.sine + dy * place.cosine};
}

// decomp2: sprite_story_stage_select_disp, sprite_decoration_bar_disp, sprite_clear_floors_disp
static void draw_board(const StoryBoard& board, Canvas& canvas, float part) {
    const Flat flat = add_flat(canvas);
    const Colour white = {1, 1, 1, 1}, grey = rgb(128, 128, 128);
    const BoardPlace place = board_place(board, part);
    const float slide = board.last_toss.bar_slide + (board.toss.bar_slide - board.last_toss.bar_slide) * part;
    const float title = board.last_title_offset + (board.title_offset - board.last_title_offset) * part;

    // two bars, behind the board, out to the window's edges; on the board once it has landed
    const float reach = (320 + screen_spread(canvas)) / canvas.zoom + 38;
    std::array<float, 2> top = {257 + slide, 126}, bottom = {205 - slide, 330};
    if (board.toss.riding) {
        top = on_board(place, top[0], top[1]);
        bottom = on_board(place, bottom[0], bottom[1]);
    }
    for (float x = top[0]; x < 320 + reach; x += 38) {
        put_picture(board, canvas, flat, stm_bar, x, top[1], 1, 0, rgb(144, 128, 128), 6);
    }
    for (float x = bottom[0]; x > 320 - reach; x -= 38) {
        put_picture(board, canvas, flat, stm_bar, x, bottom[1], 1, 0, white, 6);
    }
    if (place.scale <= 0) {
        return;
    }

    // the board, a frame round each stage, and a ball in each not beaten
    const float board_turn = static_cast<float>(static_cast<Angle>(place.rot + 0xAAA)) * 360 / 65536;
    put_picture(board, canvas, flat, stm_board, place.x, place.y, place.scale, board_turn, white, 5);
    for (int i = 0; i < story_stages; ++i) {
        const auto [x, y] = on_board(place, story_places[i][0], story_places[i][1]);
        put_picture(board, canvas, flat, stm_disc, x, y, place.scale, 0, white, 4);
        if (board.beaten[i] || board.balls.halves < 0) {
            continue;
        }
        const BoardBall& now = board.board[static_cast<std::size_t>(i)];
        const BoardBall& last = board.last_board[static_cast<std::size_t>(i)];
        Mtx ball_place = translation(flat_at(canvas, flat, x, y));
        const float size = 56 * place.scale * flat.unit * canvas.zoom;
        scale(ball_place, {size, size, size});
        rotate_y(ball_place, 0x8000); // the original's mirror, seen from the screen's side
        rotate_y(ball_place, blend_angle(last.rot_y, now.rot_y, part));
        rotate_x(ball_place, blend_angle(last.rot_x, now.rot_x, part));
        rotate_z(ball_place, blend_angle(last.rot_z, now.rot_z, part));
        // decomp2: draw_storysel_ball_colored_half and _clear_half, kind 0: the far one first
        BallLook look;
        look.place = ball_place;
        look.colour = i;
        const std::size_t from = flat.scene->models.size();
        const bool facing = transform_vector(multiply(flat.scene->camera, ball_place), {0, 0, -1}).z > 0;
        for (const bool coloured : {!facing, facing}) { // the one put in last is drawn first
            look.glow = {0, 0, 0, coloured ? 0.3f : 0.025f}; // g_stores_doubles2: alpha added after
            draw_ball2_half(board.balls, look, 0, coloured, *flat.scene, true);
        }
        ball_draws(flat, from, 0);
    }

    // the ape on the stage under the cursor, nearer than the balls: the original's depth -98 against
    // their -28, and its size -84 times the board's
    const float ape_x = board.last_toss.ape_x + (board.toss.ape_x - board.last_toss.ape_x) * part;
    const float ape_y = board.last_toss.ape_y + (board.toss.ape_y - board.last_toss.ape_y) * part;
    const auto [stand_x, stand_y] = on_board(place, ape_x, ape_y);
    draw_show_ape2(board.ape, canvas, *flat.scene, stand_x, stand_y, 84 * place.scale, part, 70);

    // a socket for each stage and a ball for each beaten, in the order they were, linked
    const float left = floors_x + 3 * title;
    const Colour brown = rgb(0x60, 0x34, 0x13);
    for (int i = 0; i < story_stages; ++i) {
        const RowBall& ball = board.row[static_cast<std::size_t>(i)];
        const RowBall& last = board.last_row[static_cast<std::size_t>(i)];
        const float x = left + floors_step * static_cast<float>(i);
        const float grow = std::max(last.scale + (ball.scale - last.scale) * part, 0.0f);
        const float frame = std::max(grow, 1.0f);
        const bool beaten = ball.colour >= 0;
        put_picture(board, canvas, flat, stm_shadow, x, floors_y, frame, 0, brown, 3);
        put_picture(board, canvas, flat, stm_socket, x, floors_y, frame, 0, beaten ? white : grey, 1);
        if (i + 1 < story_stages) {
            const bool next = board.row[static_cast<std::size_t>(i) + 1].colour >= 0;
            put_picture(board, canvas, flat, stm_link, x + floors_step / 2, floors_y, 1, 0, brown, 3);
            put_picture(board, canvas, flat, stm_link_lit, x + floors_step / 2, floors_y, 1, 0, next ? white : grey, 2);
        }
        if (!beaten || grow <= 0 || board.balls.first < 0) {
            continue;
        }
        Mtx ball_place = translation(flat_at(canvas, flat, x, floors_y));
        const float size = 24 * grow * flat.unit * canvas.zoom;
        scale(ball_place, {size, size, size});
        rotate_y(ball_place, 0x8000);
        rotate_y(ball_place, blend_angle(last.rot_y, ball.rot_y, part));
        rotate_x(ball_place, blend_angle(last.rot_x, ball.rot_x, part));
        // decomp2: draw_ball_hemispheres_fixed_light, kind 2
        BallLook look;
        look.place = ball_place;
        look.colour = ball.colour;
        look.glow = {0, 0, 0, 0.25f}; // g_stores_doubles2
        const std::size_t from = flat.scene->models.size();
        draw_ball2(board.balls, look, 2, *flat.scene, {1, 1, 1, 1}, true);
        ball_draws(flat, from, -1);
    }
}

// each letter grows in over four steps. decomp2: sprite_scen_stagesel_stage_name_disp
static void draw_name(Canvas& canvas, const StoryBoard& board, const std::string& name, float part) {
    if (board.typed <= 0 || name.empty()) {
        return;
    }
    const std::string text = "~ " + name + " ~";
    const float width = text_width(Font::text2, text);
    const float squeeze = width > name_most ? name_most / width : 1;
    const float typed = static_cast<float>(board.typed - 1) + part;
    const float shown = board.last_name_alpha + (board.name_alpha - board.last_name_alpha) * part;
    float x = name_x - width * squeeze / 2;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const std::string letter = text.substr(i, 1);
        const float advance = text_width(Font::text2, letter) * squeeze;
        const float t = typed - 4 * static_cast<float>(i);
        const float grow = std::clamp((16 - t) / 8, 1.0f, 2.0f);
        const float alpha = grow > 1.9f ? 0 : std::clamp(t / 8, 0.0f, 1.0f) * shown;
        if (alpha > 0 && letter != " ") {
            for (const bool shadow : {true, false}) {
                Look look;
                look.align = Align::centre;
                look.x = x + advance / 2 + (shadow ? 2 * grow : 0);
                look.y = name_y + (shadow ? 2 * grow : 0);
                look.scale_x = grow * squeeze;
                look.scale_y = grow;
                look.colour = shadow ? rgb(32, 32, 0, alpha) : Colour{1, 1, 0, alpha};
                draw_text(canvas, Font::text2, letter, look);
            }
        }
        x += advance;
    }
}

void step_story_board(StoryBoard& board, Canvas& canvas, const World& world, ScreenFade& fade, float seconds) {
    if (!board.tried) {
        load_models(board, canvas);
    }
    load_show_ape2(board.ape, canvas, 0, board.wait_loads); // decomp2: g_load_ape_gameplay_variant0(0, 0): AiAi
    if (!board.open || world.story_world != board.world || world.menu.steps < board.menu_steps ||
        board_seed(world) != board.seed) {
        start_board(board, world);
        // back from a stage: in from white. decomp2: dmd_scen_return_init
        if (world.menu.back) {
            fade.colour = {1, 1, 1, 1};
            start_screen_fade(fade, FadeKind::in, fade.colour, story_fade_steps);
        }
    }
    board.menu_steps = world.menu.steps;

    // steps of the original's 60 a second, drawn between the last two
    for (board.pending = std::min(board.pending + seconds * 60, 4.0f); board.pending >= 1; board.pending -= 1) {
        step_board(board, canvas, world);
    }

    // 60 steps after A, the white fade. decomp2: scen_sel.c case 6, dmd_scen_game_init
    if (story_leave_steps(world) >= story_pick_steps - story_fade_steps && !board.fade_started) {
        start_screen_fade(fade, FadeKind::out, {1, 1, 1, 1}, story_fade_steps);
        board.fade_started = true;
    }
}

void draw_story_board3d(StoryBoard& board, Canvas& canvas, const World& world) {
    const float part = board.pending;
    draw_story_preview(board, canvas, world, part, 1);
    draw_board(board, canvas, part);
    const int floor = world.story_world * story_stages + world.menu.cursor + 1;
    const int stage = static_cast<int>(course_floors(Course::story)[static_cast<std::size_t>(floor - 1)].stage);
    draw_name(canvas, board, stage2_name(canvas, stage), part);
}
