// The standings after a Rush or Race stage, and at the end of the course: everyone's monkeys.
#include "party.hpp"
#include "render/sprite_frame.hpp"
#include "screens/prompts.hpp"
#include "screens/rush_hud.hpp"
#include "screens/ui.hpp"
#include "state.hpp"
#include "world/course.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <cmath>

static float clamp01(float value) {
    return std::clamp(value, 0.0f, 1.0f);
}

static float ease(float t) {
    t = clamp01(t);
    return t * t * (3 - 2 * t);
}

static constexpr float time_right = 486; // the stage's times end here

static bool at_results(const World& world) {
    return world.end == StageEnd::results;
}

// the totals count once the stage's have been seen
static bool totals_in(const World& world, int steps) {
    return at_results(world) || steps >= rush_totals_steps;
}

// what each does: the best dance, down to a sulk
static void pick_motion(const World& world, int player, int place, MotionGroup& group, int& index) {
    const RushPlayer& mine = world.rush.players[player];
    const bool made = at_results(world) ? mine.points > 0 : mine.best > 0;
    if (!made) {
        group = MotionGroup::sad;
        index = 2 + player % 2;
        return;
    }
    group = MotionGroup::goal;
    index = std::max(10 - 2 * place, 0);
}

void step_rush_show(RushShow& show, const MotionSet& set, const World& world, Audio& audio) {
    if (!rush_show_up(world)) {
        show = {};
        return;
    }
    if (show.steps == 0) {
        audio_play(audio, at_results(world) ? sound_congratulations : sound_result);
        audio_play(audio, sound1(at_results(world) ? 198 : 193));
        for (BoardRow& row : show.rows) {
            row = {};
        }
    }
    show.steps += 1;
    std::array<int, max_players> order{};
    const int count = rush_standings(world, order, !totals_in(world, show.steps));
    for (int place = 0; place < count; ++place) {
        const int player = order[place];
        BoardRow& row = show.rows[player];
        if (row.place < 0) {
            row.y = static_cast<float>(place);
        } else if (place > row.place) {
            row.knocked = 60;
        } else if (place < row.place) {
            row.flash = 60;
        }
        row.place = place;
        step_row(row);
        MotionGroup group;
        int index;
        pick_motion(world, player, place, group, index);
        const float yaw = 20 * std::sin(static_cast<float>(show.steps + player * 40) * 0.02f);
        step_show_monkey(set, show.monkeys[player], world.players[player].monkey, group, index, yaw);
    }
    if (show.steps == rush_totals_steps && !at_results(world)) {
        audio_play(audio, sound_count);
    }
}

static const char* course_title(Course course) {
    switch (course) {
    case Course::beginner:
        return "BEGINNER";
    case Course::advanced:
        return "ADVANCED";
    case Course::expert:
        return "EXPERT";
    case Course::beginner_extra:
        return "BEGINNER EXTRA";
    case Course::advanced_extra:
        return "ADVANCED EXTRA";
    case Course::expert_extra:
        return "EXPERT EXTRA";
    case Course::master:
        return "MASTER";
    case Course::beginner2:
        return "BEGINNER";
    case Course::advanced2:
        return "ADVANCED";
    case Course::expert2:
        return "EXPERT";
    case Course::beginner2_extra:
        return "BEGINNER EXTRA";
    case Course::advanced2_extra:
        return "ADVANCED EXTRA";
    case Course::expert2_extra:
        return "EXPERT EXTRA";
    case Course::master2:
        return "MASTER";
    case Course::master2_extra:
        return "MASTER EXTRA";
    case Course::story:
        return "STORY";
    case Course::none:
        break;
    }
    return "PRACTICE";
}

static void draw_heading(State& state, Canvas& canvas, float t) {
    const World& world = state.seen;
    const float in = ease(t / 20);
    const bool results = at_results(world);
    std::string title = results ? "CONGRATULATIONS" : world.rush.skipped ? "SKIPPED" : "RESULT";
    const float squeeze = results ? 0.6f : 0.9f;
    draw_text(canvas, Font::asc_72x64, banner_text(title),
              {.x = 320, .y = 48, .align = Align::centre, .scale_x = squeeze * (2 - in),
               .scale_y = 0.8f * (2 - in), .colour = {1, 0.88f, 0.1f, in}});
    const std::string kind = world.rush.mode == CourseMode::race ? "RACE" : "RUSH";
    const std::string under = results ? std::string(course_title(world.run.course)) + " " + kind
                                      : "FLOOR " + std::to_string(world.run.floor) + "  " + kind;
    draw_text(canvas, Font::asc_32x32, under,
              {.x = 320, .y = 96, .align = Align::centre, .scale_x = 0.8f, .scale_y = 0.8f,
               .colour = {1, 1, 1, in}});
    // the winner went through a warp goal
    if (const int jump = rush_jump_floor(world); jump > 0 && !results) {
        draw_text(canvas, Font::asc_16x16, "ON TO FLOOR " + std::to_string(jump),
                  {.x = 70, .y = 128, .align = Align::left_centre, .colour = {0.4f, 0.85f, 1, in}});
    }
}

// the kit's wood (ui.cpp draw_wood) as a frame only, its edges `thick` across: what is inside shows through
static void draw_wood_frame(Canvas& canvas, const Part& box, float thick, float alpha) {
    static constexpr float edge = 14, wood_width = 416, wood_height = 208;
    const Bitmap wood = canvas.look2 ? bmp2_com_wood : bmp_com_menu_kiwaku_l2;
    const float from_x[4] = {0, edge, wood_width - edge, wood_width};
    const float from_y[4] = {0, edge, wood_height - edge, wood_height};
    const float to_x[4] = {0, thick, box.width - thick, box.width};
    const float to_y[4] = {0, thick, box.height - thick, box.height};
    Look look;
    look.x = box.x;
    look.y = box.y;
    look.colour.a = alpha;
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            if (row == 1 && column == 1) {
                continue;
            }
            draw_quad(canvas, wood,
                      {from_x[column], from_y[row], from_x[column + 1] - from_x[column], from_y[row + 1] - from_y[row]},
                      to_x[column], to_y[row], to_x[column + 1] - to_x[column], to_y[row + 1] - to_y[row], look);
        }
    }
}

// the garden stands far behind the monkeys: the sprites just drawn go into their scene as quads that keep
// their place on screen (as attract_logo.cpp's sink_into_scene)
static void sink_garden(Frame& frame, Scene& scene, std::size_t first) {
    static constexpr float depth = 200; // the monkeys stand at 20
    const float per_pixel = depth * std::tan(scene.fov_y * 3.14159265f / 360) / 240;
    for (std::size_t i = first; i < frame.sprites.size(); ++i) {
        const Sprite& sprite = frame.sprites[i];
        const float left = (sprite.x - 320) * per_pixel, right = (sprite.x + sprite.width - 320) * per_pixel;
        const float top = (240 - sprite.y) * per_pixel, bottom = (240 - sprite.y - sprite.height) * per_pixel;
        Quad quad;
        quad.texture = sprite.texture;
        quad.corners[0] = {left, top, -depth};
        quad.corners[1] = {right, top, -depth};
        quad.corners[2] = {right, bottom, -depth};
        quad.corners[3] = {left, bottom, -depth};
        const float uv[4][2] = {{sprite.uv[0], sprite.uv[1]}, {sprite.uv[2], sprite.uv[1]},
                                {sprite.uv[2], sprite.uv[3]}, {sprite.uv[0], sprite.uv[3]}};
        std::copy(&uv[0][0], &uv[0][0] + 8, &quad.uv[0][0]);
        quad.colour = sprite.colour;
        quad.blend = SpriteBlend::alpha;
        scene.quads.push_back(quad);
    }
    frame.sprites.resize(first);
}

// the ranking's garden behind everything, the monkeys in front of it in a wooden box each
static void draw_garden(Canvas& canvas, Scene& scene, const Part& given, float row_gap) {
    // drawn unzoomed, so it still reaches the window's edges
    const float zoom = canvas.zoom;
    canvas.zoom = 1;
    const SpriteFrame frame = sprite_frame(canvas.renderer.width, canvas.renderer.height);
    const float scale = 1 + std::max(frame.spread / 320, frame.y / frame.scale / 240);
    const std::size_t first = canvas.frame.sprites.size();
    Look look;
    look.x = 320 - 320 * scale;
    look.y = 240 - 240 * scale;
    draw_quad(canvas, bmp_rnk_mini_bg, {0, 0, 640, 480}, 0, 0, 640 * scale, 480 * scale, look);
    sink_garden(canvas.frame, scene, first);
    // a wooden box each, the boxes sharing their edges
    const Part hole = {320 + (given.x - 320) * zoom, 240 + (given.y - 240) * zoom, given.width * zoom,
                       given.height * zoom};
    row_gap *= zoom;
    const float thick = 10 * zoom, out = 6 * zoom;
    for (float y = hole.y; y < hole.y + hole.height - 8; y += row_gap) {
        draw_wood_frame(canvas, {hole.x - out, y - out, hole.width + 2 * out, row_gap + 2 * out}, thick, 1);
    }
    canvas.zoom = zoom;
}

void draw_rush_show(State& state, Canvas& canvas, float alpha) {
    const World& world = state.seen;
    const RushShow& show = state.rush_show;
    if (!rush_show_up(world) || show.steps == 0) {
        return;
    }
    const float t = static_cast<float>(show.steps) + alpha;
    std::array<int, max_players> order{};
    const int count = rush_standings(world, order, false);
    const bool totals = totals_in(world, show.steps);
    const bool race = world.rush.mode == CourseMode::race;
    const bool results = at_results(world);
    const float gap = count > 5 ? 40.0f : 56.0f;
    const float top = 140 + gap / 2;

    // the stage goes dark, and the garden comes up
    if (t < 15) {
        draw_dim(canvas, ease(t / 15));
        return;
    }
    Scene& scene = add_show(canvas);
    scene.clear = true;
    draw_garden(canvas, scene, {64, top - gap / 2, 104, static_cast<float>(count) * gap}, gap);
    draw_dim(canvas, 1 - ease((t - 15) / 12));
    draw_heading(state, canvas, t);
    const float heads = ease((t - 16) / 16);
    // the columns' names on a plank of their own over the rows'
    const float heads_y = top - gap / 2 - 15;
    draw_wood(canvas, 380, heads_y - 13, 220, 26, heads);
    Colour head_colour = ui_dull;
    head_colour.a = heads;
    if (!results && !race) {
        draw_text(canvas, Font::asc_16x16, "TIME",
                  {.x = time_right, .y = heads_y, .align = Align::right_centre, .scale_x = 0.8f, .scale_y = 0.8f,
                   .colour = head_colour});
    }
    draw_text(canvas, Font::asc_16x16, race ? "FLOORS WON" : "POINTS",
              {.x = 588, .y = heads_y, .align = Align::right_centre, .scale_x = 0.8f, .scale_y = 0.8f,
               .colour = head_colour});
    for (int i = 0; i < count; ++i) {
        const int player = order[i];
        const BoardRow& row = show.rows[player];
        const RushPlayer& mine = world.rush.players[player];
        const float y = top + row_drawn_y(row, alpha) * gap;
        // each slides in after the one above
        const float in = ease((t - 16 - 8 * static_cast<float>(row.place)) / 16);
        const float x = 500 * (1 - in);
        const float drop = 300 * (1 - in) * (1 - in);
        if (in <= 0) {
            continue;
        }
        const bool first = row.place == 0 && (results || totals);
        // a plank each, the first lit, one moving up flashing
        const float flash = row.flash > 0 ? std::max(static_cast<float>(row.flash) - alpha, 0.0f) / 60 : 0;
        const float lit = (first ? 0.14f : 0) + 0.3f * flash;
        draw_wood(canvas, x + 180, y - gap / 2 + 3, 420, gap - 6, 1, {lit, lit * 0.8f, 0, 0});
        draw_text(canvas, Font::asc_32x32, std::to_string(row.place + 1),
                  {.x = x + 206, .y = y, .align = Align::centre, .scale_x = gap / 60, .scale_y = gap / 60,
                   .colour = row.place == 0 ? rgb(255, 220, 40) : ui_dull});

        ShowMonkey monkey;
        monkey.x = 116;
        monkey.y = y - drop + (row.knocked > 0 ? 3 * std::sin(static_cast<float>(row.knocked) - alpha) : 0);
        monkey.y += gap * 0.08f;
        monkey.radius = gap * (first ? 0.62f : 0.55f);
        monkey.in_ball = false;
        monkey.shirt = player;
        draw_show_monkey(state.view.monkeys, canvas, show.monkeys[player], monkey, alpha, scene);

        // the stage's: a time, or none. The name stops short of whatever is right of it
        float name_end = x + 500;
        if (!results && !race) {
            const std::string time = mine.best > 0 ? run_time(mine.best) : "-";
            const float scale = gap / 80;
            draw_text(canvas, Font::asc_32x32, time,
                      {.x = x + time_right, .y = y, .align = Align::right_centre, .scale_x = scale,
                       .scale_y = scale, .colour = mine.best > 0 ? ui_dull : ui_gone});
            name_end = x + time_right - text_width(Font::asc_32x32, time) * scale;
        }
        const float most = name_end - 14 - (x + 232);
        draw_words_fit(canvas, fit_name(player_name(state, player), gap / 56, most), x + 232, y,
                       Align::left_centre, first ? ui_bright : ui_dull, gap / 56, most);
        if (!results && !race) {
            const int gained = mine.points - mine.before;
            if (gained > 0 && !totals) {
                draw_text(canvas, Font::num_22x22, "+" + std::to_string(gained),
                          {.x = x + 496, .y = y, .align = Align::left_centre, .scale_x = 0.7f, .scale_y = 0.7f, .colour = rgb(90, 255, 110)});
            }
        }
        const int points = totals ? mine.points : mine.before;
        const float pop = row.flash > 0 ? 1 + 0.3f * std::max(static_cast<float>(row.flash) - alpha, 0.0f) / 60 : 1;
        draw_text(canvas, Font::num_22x22, std::to_string(points),
                  {.x = x + 588, .y = y, .align = Align::right_centre, .scale_x = pop, .scale_y = pop});
    }
    const float wait = results ? 90.0f : rush_totals_steps;
    if (t >= wait && static_cast<int>(t) % 60 < 40) {
        draw_prompt_words(canvas, canvas.seat, "Press {accept}", 320, 460, Align::centre, {1, 1, 1, 1}, 1);
    }
}
