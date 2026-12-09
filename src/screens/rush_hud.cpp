#include "screens/rush_hud.hpp"
#include "render/sprite_frame.hpp"

#include "party.hpp"
#include "screens/ui.hpp"
#include "state.hpp"
#include "world/course.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

// what is said of a high score: they take turns
struct Praise {
    const char* words;
    SoundId voice;
};
static constexpr Praise praises[16] = {
    {"WOW!", sound_new_record},          {"FANTASTIC!", sound2(886)},
    {"BANANAS!", sound_best_record},     {"EXCELLENT!", sound1(455)},
    {"BINGO!", sound2(669)},             {"GO APE!", sound_new_record},
    {"GREAT!", sound2(890)},             {"HOLE IN ONE!", sound1(469)},
    {"TOO FAST!", sound_best_record},    {"VERY GOOD!", sound1(429)},
    {"NO WAY!", sound_new_record},       {"STRIKE!", sound1(460)},
    {"ALRIGHT!", sound1(481)},           {"OH BABY!", sound_best_record},
    {"PERFECT!", sound1(464)},           {"TOP BANANA!", sound_new_record},
};
static constexpr float board_right = 634, board_top = 14, board_width = 210;
static constexpr float clock_right = 410; // the clock's hundredths end about here

static float clamp01(float value) {
    return std::clamp(value, 0.0f, 1.0f);
}

static float ease(float t) {
    t = clamp01(t);
    return t * t * (3 - 2 * t);
}

std::string run_time(int steps) {
    const int hundredths = steps * 100 / 60;
    char text[24];
    if (hundredths >= 6000) {
        std::snprintf(text, sizeof text, "%d:%02d.%02d", hundredths / 6000, hundredths / 100 % 60,
                      hundredths % 100);
    } else {
        std::snprintf(text, sizeof text, "%d.%02d", hundredths / 100, hundredths % 100);
    }
    return text;
}

std::string fit_name(const std::string& name, float scale, float most) {
    static constexpr float least_squeeze = 0.72f;
    if (text_width(Font::text, name) * scale * least_squeeze <= most) {
        return name;
    }
    std::string cut = name;
    while (cut.size() > 1 && text_width(Font::text, cut + ".") * scale * least_squeeze > most) {
        cut.pop_back();
    }
    return cut + ".";
}

std::string banner_text(const std::string& text) {
    std::string out = text;
    std::replace(out.begin(), out.end(), '!', '[');
    return out;
}

void step_row(BoardRow& row) {
    row.speed = (row.speed + (static_cast<float>(row.place) - row.y) * 0.1f) * 0.74f;
    row.y += row.speed;
    row.knocked = std::max(row.knocked - 1, 0);
    row.flash = std::max(row.flash - 1, 0);
}

float row_drawn_y(const BoardRow& row, float part) {
    // where step_row takes it next, part of the way there
    const float speed = (row.speed + (static_cast<float>(row.place) - row.y) * 0.1f) * 0.74f;
    return row.y + speed * part;
}

// everyone to their place on the board; the ones a newcomer pushes down feel it
static void place_rows(RushHud& hud, const World& world) {
    std::array<int, max_players> order{};
    // a race's board is the floors won
    const int count = world.rush.mode == CourseMode::race ? rush_standings(world, order, false)
                                                          : rush_order(world, order);
    for (int i = 0; i < max_players; ++i) {
        if (!plays(world.players[i])) {
            hud.rows[i] = {};
        }
    }
    for (int place = 0; place < count; ++place) {
        BoardRow& row = hud.rows[order[place]];
        if (row.place < 0) {
            row.y = static_cast<float>(place);
        } else if (place > row.place) {
            row.knocked = 70;
            row.speed += 0.5f;
        }
        row.place = place;
    }
}

static void start_moment(RushHud& hud, const World& world, const Cue& cue, Audio* audio) {
    hud.moment = 0;
    hud.who = cue.player;
    // the first on a course is always the first of them
    const int nth = std::max<int>(cue.value, 1) - 1;
    hud.which = nth == 0 ? 0 : 1 + (nth * 7 + static_cast<int>(world.run.course)) % 15;
    hud.time = world.rush.players[cue.player].best;
    hud.hero = {};
    if (audio) {
        audio_play(*audio, praises[hud.which].voice);
        audio_play(*audio, sound1(193)); // the crowd
        audio_play(*audio, sound1(14));
    }
}

static void step_moment(RushHud& hud, const MotionSet& set, const World& world, Audio* audio) {
    if (hud.moment < 0) {
        return;
    }
    hud.moment += 1;
    const int monkey = world.players[hud.who].monkey;
    const int t = hud.moment;
    // it whirls round as it goes to its place
    const float whirl =
        360 * 2 * ease(static_cast<float>(t - moment_land + 22) / 22) + 360 * ease(t / 24.0f);
    const int dance = (hud.which % 6) * 2;
    step_show_monkey(set, hud.hero, monkey, MotionGroup::goal, dance, whirl);
    if (t == moment_land) {
        hud.rows[hud.who].flash = 120;
        place_rows(hud, world);
        hud.rows[hud.who].y = static_cast<float>(hud.rows[hud.who].place);
        hud.rows[hud.who].speed = 0;
        if (audio) {
            SoundArgs args;
            args.monkey = monkey;
            audio_play(*audio, sound_land_hard, args);
            audio_play(*audio, sound1(312)); // a heavy drop
            audio_play(*audio, sound_monkey_laugh, args);
        }
    }
    if (t >= moment_steps || !world.players[hud.who].here) {
        hud.moment = -1;
    }
}

// this player's own goals
static void step_goal(RushHud& hud, const World& world, int player, Audio* audio) {
    const RushPlayer& mine = world.rush.players[player];
    const Ball* ball = find_ball(world, player);
    const bool in_goal = ball && ball->state == BallState::goal;
    if (!in_goal) {
        hud.goal_steps = -1;
    } else if (hud.goal_steps < 0) {
        hud.goal_steps = 0;
        hud.goal_time = std::max(run_steps(*ball), 1);
        hud.goal_first = hud.own_best == 0;
        hud.goal_behind = hud.goal_time - hud.own_best;
        if (audio && hud.moment < 0) {
            audio_play(*audio, sound_goal);
        }
    } else {
        hud.goal_steps += 1;
    }
    hud.own_best = mine.best;
}

static void step_sounds(const World& world, const RushHud& hud, Audio& audio) {
    if (hud.over_steps == 60 && world.clock > 0) {
        audio_play(audio, sound_finish);
    }
}

void step_rush_hud(RushHud& hud, const MotionSet& set, const World& world, int player, Audio& own,
                   bool first) {
    Audio* audio = first ? &own : nullptr; // what everyone sees
    if (!tries_freely(world)) {
        return;
    }
    if (hud.starts != world.starts) {
        hud = {};
        hud.starts = world.starts;
    }
    bool record = false;
    for (int i = 0; i < world.cue_count; ++i) {
        const Cue& cue = world.cues[i];
        if (cue.kind == CueKind::rush_record) {
            if (hud.moment >= 0 && hud.moment < moment_land) {
                place_rows(hud, world); // cut short by a better one
            }
            start_moment(hud, world, cue, audio);
            record = true;
        } else if (cue.kind == CueKind::rush_best) {
            hud.rows[cue.player].flash = 90;
        }
    }
    if (!record) {
        step_moment(hud, set, world, audio);
    }
    // the board waits for the monkey to land on it
    if (hud.moment < 0 || hud.moment >= moment_land) {
        place_rows(hud, world);
    }
    for (BoardRow& row : hud.rows) {
        step_row(row);
    }
    step_goal(hud, world, player, &own);
    step_nudges_shown(hud, world, audio);
    hud.over_steps = world.rush.over_steps > 0 && world.end == StageEnd::none ? hud.over_steps + 1 : 0;
    if (audio) {
        step_sounds(world, hud, *audio);
    }
}

// ---------------------------------------------------------------- the leaderboard

// with multi ball the monkeys brought in come first
static std::string multi_time(const World& world, const RushPlayer& player) {
    if (monkeys_each(world) < 2) {
        return run_time(player.best);
    }
    return std::to_string(player.saved) + "x " + run_time(player.best);
}

static int board_count(const World& world) {
    int count = 0;
    for (const Player& player : world.players) {
        count += plays(player);
    }
    return count;
}

// as big as the HUD's zoom (the UI scale, more in a split view), but clear of the clock, which
// grows about the middle
// how far right the board (anchor 1) moves on a wide window, with the HUD width
static float board_shift(const Canvas& canvas) {
    return anchor_shift(1, screen_spread(canvas), canvas.frame.hud_width);
}

static float board_size(const Canvas& canvas, float zoom) {
    const float clock = 320 + (clock_right - 320) * zoom;
    const float room = (board_right - 12 - 8 - clock + board_shift(canvas)) / board_width;
    return std::min(zoom, std::max(room, 0.8f));
}

// where the board is and how big
struct BoardPlace {
    float size;
    float right, left, top;
    float line; // a line's height
};

// the board and the moment are drawn unzoomed: they grow by `zoom` themselves, from the corner
static BoardPlace board_place(const Canvas& canvas, int count, float zoom) {
    BoardPlace board;
    board.size = board_size(canvas, zoom);
    board.right = board_right;
    board.left = board_right - board_width * board.size;
    board.top = board_top;
    board.line = (count <= 4 ? 30.0f : 24.0f) * board.size;
    return board;
}

static Colour place_colour(int place) {
    static const Colour colours[4] = {rgb(255, 220, 40), rgb(214, 224, 236), rgb(236, 160, 90),
                                      rgb(170, 200, 255)};
    return colours[std::clamp(place, 0, 3)];
}

// how a face on the board feels about things
static Bitmap board_face(int monkey, const BoardRow& row, bool first, std::uint32_t tick) {
    static const Bitmap happy[4] = {bmp_com_icon_smile01, bmp_com_icon_gal_smile01,
                                    bmp_com_icon_kid_smile01, bmp_com_icon_gol_smile01};
    static const Bitmap upset[4] = {bmp_com_icon_ape_afraid01, bmp_com_icon_gal_afraid01,
                                    bmp_com_icon_kid_afraid01, bmp_com_icon_gol_afraid01};
    const int which = monkey % 4;
    if (row.knocked > 0) {
        return static_cast<Bitmap>(upset[which] + (row.knocked / 8) % 2);
    }
    if (first && row.flash > 0) {
        return static_cast<Bitmap>(happy[which] + (tick / 8) % 2);
    }
    return monkey_face(monkey);
}

// a soft dark bar behind a line
static void draw_bar(Canvas& canvas, float x, float y, float width, float height, Colour colour) {
    const Picture picture = find_picture(canvas, bmp_rnk_mini_bar_w);
    if (picture.width == 0) {
        return;
    }
    draw_quad(canvas, bmp_rnk_mini_bar_w,
              {0, 0, static_cast<float>(picture.width), static_cast<float>(picture.height)}, 0, 0,
              width, height, {.x = x, .y = y, .colour = colour});
}

// `clear`: the monkey itself stands at its left, which a bar would cover. Returns where the
// time starts, so a name can stop short of it
static float draw_line(Canvas& canvas, const BoardPlace& board, float y, int place, bool mine,
                       int flash, const std::string& time, bool clear = false) {
    const float k = board.size;
    const float height = board.line;
    const float lit = flash > 0 ? 0.5f + 0.5f * std::sin((static_cast<float>(flash) - canvas.part) * 0.35f) : 0;
    const Colour back = mine ? Colour{0.45f + lit * 0.5f, 0.36f + lit * 0.4f, 0, 0.66f}
                             : Colour{lit * 0.8f, lit * 0.6f, 0.06f, 0.55f};
    const float from = clear ? board.left + 46 * k : board.left - 12 * k;
    draw_bar(canvas, from, y - height / 2 + 1, board.right + 12 - from, height - 2, back);
    const float text = height / 26; // the letters' scale
    if (!time.empty() && place >= 0) {
        draw_text(canvas, Font::asc_16x16, std::to_string(place + 1),
                  {.x = board.left + 10 * k, .y = y, .align = Align::centre, .scale_x = text,
                   .scale_y = text, .colour = place_colour(place)});
    }
    const std::string shown = time.empty() ? "-.--" : time;
    const float right = board.right - 6 * k;
    draw_text(canvas, Font::asc_16x16p, shown,
              {.x = right,
               .y = y,
               .align = Align::right_centre,
               .scale_x = text,
               .scale_y = text,
               .colour = flash > 0 ? Colour{1, 1, lit, 1}
                         : time.empty() ? Colour{0.7f, 0.7f, 0.7f, 0.8f} : Colour{}});
    return right - text_width(Font::asc_16x16p, shown) * text;
}

// alone the times are all your own
static void draw_own_times(Canvas& canvas, const RushHud& hud, const World& world, int player, float zoom) {
    const Rush& rush = world.rush;
    BoardPlace board = board_place(canvas, 1, zoom);
    // no names: a short board
    board.left = board.right - 120 * board.size;
    for (int i = 0; i < rush_own_times; ++i) {
        if (rush.own[static_cast<std::size_t>(i)] == 0) {
            break;
        }
        const bool last = rush.own[static_cast<std::size_t>(i)] == rush.players[player].last;
        const float y = board.top + board.line / 2 + static_cast<float>(i) * board.line;
        draw_line(canvas, board, y, i, last, last && hud.goal_steps >= 0 ? 170 - hud.goal_steps : 0,
                  run_time(rush.own[static_cast<std::size_t>(i)]));
    }
}

static float row_y(const Canvas& canvas, const RushHud& hud, int player, const BoardPlace& board) {
    return board.top + board.line / 2 + row_drawn_y(hud.rows[player], canvas.part) * board.line;
}

static void draw_board(State& state, Canvas& canvas, const RushHud& hud, int player, float zoom) {
    const World& world = state.seen;
    const int count = board_count(world);
    canvas.anchor = 1;
    if (count == 1 && world.rush.mode == CourseMode::rush) {
        draw_own_times(canvas, hud, world, player, zoom);
        canvas.anchor = 0;
        return;
    }
    const BoardPlace board = board_place(canvas, count, zoom);
    const float k = board.size;
    for (int i = 0; i < max_players; ++i) {
        const BoardRow& row = hud.rows[i];
        if (!plays(world.players[i]) || row.place < 0) {
            continue;
        }
        // a new high score's time shows once it lands
        const bool held = hud.moment >= 0 && hud.moment < moment_land && i == hud.who;
        const RushPlayer& racer = world.rush.players[i];
        const bool race = world.rush.mode == CourseMode::race;
        const std::string time = held               ? ""
                                 : race             ? std::to_string(racer.points)
                                 : racer.best > 0   ? multi_time(world, racer)
                                                    : "";
        const float y = row_y(canvas, hud, i, board);
        // in the moment the monkey itself stands here
        const bool standing = hud.moment >= moment_land - 22 && i == hud.who;
        const float time_left = draw_line(canvas, board, y, row.place, i == player, row.flash, time, standing);
        if (!(hud.moment >= moment_land && hud.moment < moment_steps - 10 && i == hud.who)) {
            const float shake = row.knocked > 0 ? 2 * std::sin(static_cast<float>(row.knocked) - canvas.part) : 0;
            draw_bitmap(canvas, board_face(world.players[i].monkey, row, row.place == 0, canvas.tick),
                        {.x = board.left + 33 * k + shake,
                         .y = y,
                         .align = Align::centre,
                         .scale_x = board.line / 92,
                         .scale_y = board.line / 92 * 0.65f});
        }
        const float name_x = board.left + 48 * k;
        const float most = std::max(time_left - 8 * k - name_x, 10.0f);
        draw_words_fit(canvas, fit_name(player_name(state, i), board.line / 40, most), name_x, y - 1,
                       Align::left_centre, i == player ? ui_bright : Colour{1, 1, 1, 1}, board.line / 40, most);
    }
    canvas.anchor = 0;
}

// ---------------------------------------------------------------- a new high score

struct Letter {
    float x, y, scale, turn, alpha;
};

// the ways in: how letter i stands, t steps after its turn came; `middle` is how far right of
// the word's middle it is
static Letter letter_in(int way, int i, float t, float middle) {
    Letter at = {0, 0, 1, 0, clamp01(t / 6)};
    const float in = clamp01(t / 14);
    const float bounce = std::abs(std::cos(t * 0.25f)) * std::exp(-t * 0.12f);
    const float side = i % 2 == 0 ? -1.0f : 1.0f;
    switch (way) {
    case 0: // drop and bounce
        at.y = -110 * bounce;
        break;
    case 1: // slam down out of the screen
        at.scale = 1 + 1.2f * (1 - in) * (1 - in);
        at.alpha *= in;
        break;
    case 2: // whirl up
        at.scale = ease(in) * (1 + 0.2f * bounce);
        at.turn = (1 - ease(in)) * 540 * side;
        break;
    case 3: // out of the middle, and a little past
        at.x = -middle * (1 - ease(in)) + 0.15f * middle * std::sin(in * 3.14159f);
        at.scale = 0.4f + 0.6f * ease(in);
        break;
    case 4: // up from below, and over
        at.y = 160 * (1 - ease(in)) - 40 * bounce * in;
        at.turn = 180 * (1 - ease(in)) * side;
        break;
    default: // rolling in
        at.x = -260 * (1 - ease(clamp01(t / 20)));
        at.turn = at.x * 1.2f;
        break;
    }
    // then they won't keep still
    if (t > 14) {
        at.y += 4 * std::sin(t * 0.3f + static_cast<float>(i));
        at.turn += 5 * std::sin(t * 0.22f + static_cast<float>(i) * 1.7f);
    }
    return at;
}

// between `left` and `right`, as near the middle as it fits; returns its middle
static float draw_praise(Canvas& canvas, const RushHud& hud, float t, float y, float size, float left,
                         float right) {
    static const Colour colours[6] = {rgb(255, 230, 40), rgb(255, 150, 40), rgb(255, 90, 90),
                                      rgb(255, 110, 220), rgb(120, 200, 255), rgb(120, 255, 120)};
    const std::string text = banner_text(praises[hud.which].words);
    const float most = std::min(560.0f, right - left);
    const float width = text_width(Font::asc_72x64, text);
    const float scale = std::min(size, most / width);
    const float leave = ease((t - moment_land - 5) / (moment_words - moment_land - 5.0f));
    const float start = std::clamp(320 - width * scale / 2, left, right - width * scale);
    const float middle = start + width * scale / 2;
    // the ways that move letters sideways move them all at once, so none goes over another
    const int way = hud.which % 6;
    const float stagger = way == 3 || way == 5 ? 0.0f : 3.0f;
    float x = start;
    canvas.group_x = middle; // the words grow about their middle as one
    canvas.group_y = y;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const std::string one = text.substr(i, 1);
        const float wide = text_width(Font::asc_72x64, one) * scale;
        const Letter at = letter_in(way, static_cast<int>(i), t - stagger * static_cast<float>(i),
                                    x + wide / 2 - middle);
        Look look;
        look.x = x + wide / 2 + at.x;
        look.y = y + at.y;
        // off to the board
        look.x += (board_right - 90 - look.x) * leave;
        look.y += (board_top + 14 - look.y) * leave;
        look.scale_x = look.scale_y = scale * at.scale * (1 - 0.8f * leave);
        look.turn = at.turn;
        look.align = Align::centre;
        look.colour = colours[(i + static_cast<std::size_t>(t) / 5) % 6];
        look.colour.a = at.alpha * (1 - leave * leave);
        const float shine = std::max(0.0f, std::sin(t * 0.5f - static_cast<float>(i)));
        look.add = {0.3f * shine, 0.3f * shine, 0.3f * shine, 0};
        canvas.anchor = leave;
        if (one != " " && look.colour.a > 0) {
            draw_text(canvas, Font::asc_72x64, one, look);
        }
        x += wide;
    }
    canvas.anchor = 0;
    canvas.group_x = canvas.group_y = -1;
    return middle;
}

static void draw_sparks(Canvas& canvas, float x, float y, float t) {
    if (t < 0 || t > 40) {
        return;
    }
    for (int i = 0; i < 16; ++i) {
        const float way = static_cast<float>(i) * 0.3927f + static_cast<float>(i % 3) * 0.2f;
        const float out = (30.0f + static_cast<float>(i * 13 % 40)) * (1 - std::exp(-t * 0.12f));
        Look look;
        look.x = x + std::cos(way) * out * 1.5f;
        look.y = y + std::sin(way) * out * 0.7f + t * t * 0.02f;
        look.align = Align::centre;
        look.scale_x = look.scale_y = 1.4f - t / 40;
        look.turn = t * 9 * (i % 2 == 0 ? 1.0f : -1.0f);
        look.colour = {1, 1, i % 2 == 0 ? 0.4f : 1.0f, 1 - t / 40};
        look.blend = SpriteBlend::add;
        draw_bitmap(canvas, bmp_fgt_shine, look);
    }
}

// the monkey comes flying, shows off, and drops into its place on the board
static ShowMonkey hero_at(const Canvas& canvas, const RushHud& hud, const World& world, float t,
                          bool rolling, float zoom) {
    const float spread = screen_spread(canvas);
    const BoardPlace board = board_place(canvas, board_count(world), zoom);
    const float small = board.line * 0.62f;
    std::array<int, max_players> order{};
    const int count = rush_order(world, order);
    const int place = static_cast<int>(std::find(order.begin(), order.begin() + count, hud.who) - order.begin());
    // where it starts, shows off and ends. One still rolling has it at the side
    const float x0 = rolling ? 760 + spread : 320, y0 = rolling ? 420.0f : 560.0f;
    // from the window's edge onto the board, which the HUD width may keep further in
    const float x1 = rolling ? 574 + board_shift(canvas) : 440, y1 = rolling ? 290.0f : 310.0f;
    const float x2 = board.left + 33 * board.size + board_shift(canvas);
    const float y2 = board.top + board.line / 2 + static_cast<float>(place) * board.line;
    const float big = (rolling ? 44.0f : 78.0f) * zoom;

    ShowMonkey show;
    const float in = ease(t / 24);
    const float go = clamp01((t - moment_land + 22) / 22);
    show.x = x0 + (x1 - x0) * in;
    show.y = y0 + (y1 - y0) * in - 70 * std::sin(in * 3.14159f);
    show.radius = big * (1 + 0.06f * std::sin(t * 0.3f));
    if (go > 0) {
        // up and over, then down on it
        show.x += (x2 - show.x) * ease(go);
        show.y += (y2 - show.y) * ease(go);
        show.y -= 60 * std::sin(go * 3.14159f) * (hud.which % 3 == 0 ? 1.6f : 1.0f);
        show.radius += (small - show.radius) * go * go;
        show.turn = (1 - go) * go * 4 * 180 * (hud.which % 2 == 0 ? 1.0f : -1.0f);
    }
    if (t >= moment_land) {
        // it squashes the board, and bobs there a while
        const float since = t - moment_land;
        show.x = x2;
        show.y = y2 - 10 * std::abs(std::sin(since * 0.2f)) * std::exp(-since * 0.03f);
        show.radius = small * (1 + 0.5f * std::exp(-since * 0.15f));
        show.radius *= clamp01((moment_steps - t) / 10);
        show.turn = 0;
    }
    show.ball_colour = world.players[hud.who].ball_colour;
    show.shirt = hud.who;
    return show;
}

static void draw_moment(State& state, Canvas& canvas, const RushHud& hud, int player, float alpha,
                        float zoom) {
    if (hud.moment < 0) {
        return;
    }
    const World& world = state.seen;
    const float t = static_cast<float>(hud.moment) + alpha;
    const Ball* ball = find_ball(world, player);
    const bool rolling = ball && ball->state == BallState::play && world.rush.over_steps == 0;
    const bool alone = board_count(world) == 1;

    // the words, under the clock; small for one still rolling
    // the clock grows down from the top, so the words go down with it
    const float y = (rolling ? 158.0f : 168.0f) * zoom;
    const float size = (rolling ? 0.62f : 1.0f) * zoom;
    // left of the board where they'd meet
    const int count = board_count(world);
    const BoardPlace board = board_place(canvas, count, zoom);
    const float spread = screen_spread(canvas);
    const bool own = alone && world.rush.mode == CourseMode::rush;
    const float board_left = (own ? board.right - 120 * board.size : board.left) + board_shift(canvas) - 24;
    const float board_bottom = board.top + board.line * static_cast<float>(own ? rush_own_times : count);
    const bool meets = y - 34 * size < board_bottom;
    const float left = 8 - spread, right = meets ? board_left : 632 + spread;
    const float middle = draw_praise(canvas, hud, t, y, size, left, right);
    // who and how fast; your own time is under your goal already. One still rolling has the ball
    // there, and the board shows it when the monkey lands
    if (t > 16 && t < moment_land + 10 && hud.who != player && !rolling) {
        const float in = ease((t - 16) / 10);
        const float line = y + 34 * size + 18;
        const float scale = (rolling ? 0.7f : 1.0f) * in * zoom;
        draw_words_fit(canvas, fit_name(player_name(state, hud.who), 0.7f, right - left), middle, line,
                       Align::centre, {1, 1, 0.3f, in}, scale, right - left);
        draw_text(canvas, Font::asc_16x16p, run_time(hud.time),
                  {.x = middle, .y = line + 26 * scale, .align = Align::centre, .scale_x = scale * 1.3f,
                   .scale_y = scale * 1.3f, .colour = {1, 1, 1, in}});
    }
    if (alone && world.rush.mode == CourseMode::rush) {
        return; // nobody to bump down, and your own monkey is already there
    }
    Scene& scene = add_show(canvas);
    draw_show_monkey(state.view.monkeys, canvas, hud.hero, hero_at(canvas, hud, world, t, rolling, zoom),
                     alpha, scene);
    canvas.anchor = 1;
    draw_sparks(canvas, board.left + 50 * board.size, row_y(canvas, hud, hud.who, board), t - moment_land);
    canvas.anchor = 0;
}

// what this player's goal came to
static constexpr int goal_time_wait = 8;
// drawn unzoomed: under GOAL!!, which grows about the middle
static void draw_goal_time(Canvas& canvas, const RushHud& hud, float zoom) {
    // after GOAL!! has come together from the corners
    if (hud.goal_steps < goal_time_wait) {
        return;
    }
    const float in = ease((static_cast<float>(hud.goal_steps - goal_time_wait) + canvas.part) / 12);
    const float y = 240 + 150 * zoom;
    draw_text(canvas, Font::asc_32x32, run_time(hud.goal_time),
              {.x = 320, .y = y, .align = Align::centre, .scale_x = in * 1.1f * zoom, .scale_y = in * 1.1f * zoom});
    if (hud.goal_first || hud.goal_steps < goal_time_wait + 10) {
        return;
    }
    const bool better = hud.goal_behind < 0;
    draw_text(canvas, Font::num_22x22,
              (better ? "-" : "+") + run_time(std::abs(hud.goal_behind)),
              {.x = 320, .y = y + 28 * zoom, .align = Align::centre, .scale_x = zoom, .scale_y = zoom,
               .colour = better ? rgb(90, 255, 110) : rgb(255, 120, 100)});
}

// ---------------------------------------------------------------- skipping

// it's decided
static void draw_over(const State& state, Canvas& canvas, const RushHud& hud, float alpha) {
    const bool waits = hud.moment >= 0 && hud.moment < moment_words; // for the praise
    if (hud.over_steps < 40 || waits) {
        return;
    }
    const World& world = state.seen;
    const float in = ease((static_cast<float>(hud.over_steps) - 40 + alpha) / 14);
    std::array<int, max_players> order{};
    rush_order(world, order);
    const bool race = world.rush.mode == CourseMode::race;
    draw_text(canvas, Font::asc_72x64, race ? "WINNER[" : world.clock > 0 ? "FINISH[" : "TIME UP[",
              {.x = 320, .y = 176, .align = Align::centre, .scale_x = 3 - 2 * in, .scale_y = 3 - 2 * in,
               .colour = {1, 0.85f, 0.1f, in}});
    if (race) {
        draw_words(canvas, player_name(state, order[0]), 320, 236, Align::centre, {1, 1, 1, in}, 1.3f);
    }
}

void draw_rush_hud(State& state, Canvas& canvas, const RushHud& hud, int player, float alpha) {
    const World& world = state.seen;
    if (!tries_freely(world) || rush_show_up(world)) {
        return;
    }
    if (world.phase != StagePhase::ready) {
        const float zoom = canvas.zoom;
        canvas.zoom = 1;
        draw_board(state, canvas, hud, player, zoom);
        draw_goal_time(canvas, hud, zoom);
        canvas.zoom = zoom;
        draw_over(state, canvas, hud, alpha);
        canvas.zoom = 1;
        draw_moment(state, canvas, hud, player, alpha, zoom);
        canvas.zoom = zoom;
    }
    draw_nudges(state, canvas, hud);
}

bool rush_show_up(const World& world) {
    return world.screen == Screen::stage && tries_freely(world) &&
           (world.end == StageEnd::standings || world.end == StageEnd::results);
}
