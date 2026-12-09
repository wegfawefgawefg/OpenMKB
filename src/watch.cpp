// Watching others, and friends' views in the corners (watch.hpp).
#include "watch.hpp"

#include "party.hpp"
#include "screens/player_badge.hpp"
#include "screens/prompts.hpp"
#include "world/step.hpp"
#include "world/invade.hpp"
#include "screens/ui.hpp"
#include "state.hpp"
#include "view/view.hpp"

#include <algorithm>

static constexpr float per_degree = 65536.0f / 360;
static constexpr float orbit_degrees = 150; // a second, the stick at the rim
static constexpr float lowest = 26 * per_degree;
static constexpr float highest = -60 * per_degree;
static constexpr float corner_part = 0.25f; // of its view's width and height
static constexpr float corner_gap = 0.015f;

void watch_event(Watch& watch, const SDL_Event& event) {
    if (event.type == SDL_EVENT_MOUSE_MOTION) {
        watch.mouse_x += event.motion.xrel;
        watch.mouse_y += event.motion.yrel;
    }
}

bool through_for_now(const World& world, int player) {
    switch (world.screen) {
    case Screen::stage: {
        // Rush and Race on a course try again after a goal: only Original's are through
        if (world.rush.mode != CourseMode::original) {
            return false;
        }
        bool any = false;
        for (const Ball& ball : world.balls) {
            if (ball.used && ball.player == player) {
                if (ball.state != BallState::goal) {
                    return false;
                }
                any = true;
            }
        }
        return any;
    }
    case Screen::race:
        return world.race.phase == RacePhase::race && world.race.racers[player].finished != 0;
    case Screen::boat:
        return world.boat.phase == BoatPhase::race && world.boat.boaters[player].finished != 0;
    case Screen::golf:
        return world.golf.golfers[player].in && world.golf.golfers[player].state == GolferState::done;
    default:
        return false;
    }
}

// someone a watcher can follow: still at it
static bool followable(const World& world, int player) {
    if (!plays(world.players[player]) || through_for_now(world, player)) {
        return false;
    }
    switch (world.screen) {
    case Screen::stage:
        return find_ball(world, player) != nullptr;
    case Screen::race:
        return !world.race.racers[player].out;
    case Screen::boat:
        return !world.boat.boaters[player].out;
    case Screen::golf:
        return world.golf.golfers[player].in != 0;
    default:
        return true;
    }
}

bool seat_watches(const State& state, int seat, int own) {
    (void)seat;
    const World& world = state.seen;
    if (world.screen == Screen::menu || own < 0) {
        return false;
    }
    return world.players[own].watching || through_for_now(world, own);
}

int watched_by_seat(State& state, int seat, int own, float seconds) {
    SeatWatch& watch = state.watch.seats[static_cast<std::size_t>(seat)];
    const std::uint16_t held = state.inputs.pads[static_cast<std::size_t>(seat)].held;
    const std::uint16_t pressed = held & ~watch.held;
    watch.held = held;
    const World& world = state.seen;
    std::vector<int> others;
    for (int i = 0; i < max_players; ++i) {
        if (i != own && followable(world, i)) {
            others.push_back(i);
        }
    }
    if (!seat_watches(state, seat, own) || others.empty()) {
        watch = {-1, 0, 0, held};
        return own;
    }

    // the bumpers (Q and E, Tab) go through who is playing
    int step = (pressed & button_l) ? -1 : (pressed & button_r) ? 1 : 0;
    if (seat == 0 && step == 0) {
        step = state.ui.tab;
    }
    if (!state.pages.open.empty()) {
        step = 0;
    }
    auto at = std::find(others.begin(), others.end(), watch.player);
    if (at == others.end()) {
        at = others.begin();
    } else if (step != 0) {
        const auto count = static_cast<int>(others.size());
        at = others.begin() + ((at - others.begin() + step + count) % count);
    }
    watch.player = *at;

    // the right stick, and the first seat's mouse, turn about them
    const CameraLook& look = state.devices.looks[static_cast<std::size_t>(seat)];
    watch.orbit -= look.right.x * orbit_degrees * per_degree * seconds;
    float up = look.right.y * orbit_degrees * seconds;
    if (seat == 0 && state.pages.open.empty()) {
        watch.orbit -= state.watch.mouse_x * state.settings.look_sensitivity * per_degree;
        up -= state.watch.mouse_y * state.settings.look_sensitivity;
    }
    watch.orbit = std::remainder(watch.orbit, 65536.0f);
    watch.pitch = std::clamp(watch.pitch + (state.settings.look_invert ? -up : up) * per_degree, highest, lowest);
    return watch.player;
}

// how far apart two players' first balls are, squared; far for those without one
static float apart(const World& world, int a, int b) {
    const Ball* one = find_ball(world, a);
    const Ball* two = find_ball(world, b);
    if (!one || !two) {
        return 1e12f;
    }
    const Vec3 d = one->pos - two->pos;
    return d.x * d.x + d.y * d.y + d.z * d.z;
}

// worth a corner: Bowling's on their own lanes, Billiards' shooters all at once aiming their own shots
static bool corner_worthy(const World& world, int player) {
    if (!followable(world, player)) {
        return false;
    }
    switch (world.screen) {
    case Screen::bowling: {
        const Bowler& bowler = world.bowling.bowlers[player];
        return world.bowling.phase == BowlingPhase::play && bowler.in && bowler.state != BowlerState::waiting &&
               bowler.state != BowlerState::pick;
    }
    case Screen::billiards:
        return world.billiards.together && world.billiards.phase == PoolPhase::aim &&
               world.billiards.shooters[player].in && !world.billiards.shooters[player].shot;
    default:
        return true;
    }
}

// whom a view really shows: Bowling's watchers see whoever is bowling
static int seen_in_view(const World& world, int shown) {
    return world.screen == Screen::bowling ? watched_bowler(world, shown) : shown;
}

void place_corner_views(State& state, const std::vector<int>& shown, const std::vector<int>& seats) {
    Watch& watch = state.watch;
    state.view.corners.clear();
    watch.corner_players.clear();
    watch.corner_seats.clear();
    const World& world = state.seen;
    // everyone in a fight sees the one ring, so a friend's view would show the same
    const bool title = !state.pages.open.empty() && state.pages.open.front().page == Page::title;
    // nor while an invasion's end card has the screen
    const bool card = world.invasion.phase == InvasionPhase::over;
    if (state.settings.friends_views <= 0 || world.screen == Screen::menu || world.screen == Screen::fight ||
        world.screen == Screen::baseball || world.screen == Screen::tennis || title ||
        card) {
        return;
    }
    const int count = static_cast<int>(shown.size());
    for (int i = 0; i < count; ++i) {
        const int me = shown[static_cast<std::size_t>(i)];
        std::vector<int> friends;
        for (int p = 0; p < max_players; ++p) {
            const bool on_screen = std::any_of(shown.begin(), shown.end(),
                                               [&](int view) { return view == p || seen_in_view(world, view) == p; });
            if (corner_worthy(world, p) && !on_screen) {
                friends.push_back(p);
            }
        }
        // the ones picked on the Party page first, then the nearest
        std::sort(friends.begin(), friends.end(), [&](int a, int b) {
            if (watch.picked[a] != watch.picked[b]) {
                return watch.picked[a] > watch.picked[b];
            }
            const float da = apart(world, me, a), db = apart(world, me, b);
            return da != db ? da < db : a < b;
        });
        // four views to a window leave room for one each
        // Bowling's pins and help are on the right: its corners stack on the left. Race's held items are
        // at the bottom right and its map at the bottom left: its corners go above them. Two at most
        const bool bowling = world.screen == Screen::bowling;
        const bool race = world.screen == Screen::race;
        const int most = count > 2 ? 1 : bowling || race ? std::min(state.settings.friends_views, 2)
                                                         : state.settings.friends_views;
        const std::array<float, 4> under = view_rect(state.view, i, count);
        for (int c = 0; c < most && c < static_cast<int>(friends.size()); ++c) {
            CornerView corner;
            corner.player = friends[static_cast<std::size_t>(c)];
            const float width = under[2] * corner_part, height = under[3] * corner_part;
            const float gap_x = under[2] * corner_gap, gap_y = under[3] * corner_gap;
            // the right edge over the bottom's words, the left over its speed and floor, then above
            // the first; the HUD is drawn over them all the same
            const float right = under[0] + under[2] - width - gap_x;
            const float left = under[0] + gap_x;
            // and above the HUD's bottom corners (85 of 480 up, grown by its zoom)
            const float above_hud = 1 - (85 * state.view.hud_zoom + 12) / 480;
            // game 2's minimap has the bottom right: above it (192 of 480 up at its biggest)
            const bool map2 = state.seen.started_game == Game::two && state.seen.screen == Screen::stage;
            const float above_map = 1 - (200 * state.view.hud_zoom + 12) / 480;
            const float bottom = under[1] + under[3] * std::min(0.85f, map2 ? above_map : above_hud) - height;
            float x = c == 1 ? left : right;
            float y = c == 1 ? bottom - under[3] * 0.07f : c == 2 ? bottom - height - gap_y : bottom;
            if (bowling) {
                x = left;
                y = bottom - static_cast<float>(c) * (height + gap_y);
            }
            if (race) {
                const float over = c == 0 ? 168 : 212; // the items' column, the map, of 480 up
                y = under[1] + under[3] * (1 - (over * state.view.hud_zoom + 12) / 480) - height;
            }
            corner.rect = {x, y, width, height};
            state.view.corners.push_back(corner);
            watch.corner_players.push_back(corner.player);
            watch.corner_seats.push_back(seats[static_cast<std::size_t>(i)]);
        }
    }
}

// a badge and a name, the badge at x; returns how wide
static void draw_badge_name(State& state, Canvas& canvas, int player, float x, float y, float scale, float most) {
    const World& world = state.seen;
    draw_player_badge(canvas, BadgeFamily::big, player, world.players[player].ball_colour,
                      {.x = x, .y = y, .align = Align::left_centre, .scale_x = scale, .scale_y = scale});
    const float badge = badge_width(BadgeFamily::big) * scale + 6;
    draw_words_fit(canvas, player_name(state, player), x + badge, y, Align::left_centre, {1, 1, 1, 1},
                   0.7f * scale, most - badge);
}

// in Fight and Race with computers, a watcher's ball plays on: say so, under the whom line
static void draw_computer_plays(State& state, Canvas& canvas, int own, float y, float zoom) {
    const World& world = state.seen;
    const bool fight = world.screen == Screen::fight && world.fight.fighters[own].in && world.fight.fighters[own].computer;
    const bool race = world.screen == Screen::race && !world.race.racers[own].out && world.race.racers[own].cpu;
    if (!world.players[own].watching || !(fight || race)) {
        return;
    }
    const std::string words = "The computer plays for you";
    const float scale = 0.6f * zoom;
    const float width = std::min(text_width(Font::text, words) * scale, 300.0f * zoom);
    const float gap = 8 * zoom;
    draw_fill(canvas, 320 - width / 2 - gap, y - 11 * zoom, width + 2 * gap, 22 * zoom, {0, 0, 0, 0.55f});
    draw_words_fit(canvas, words, 320, y, Align::centre, {1, 1, 1, 1}, scale, 300 * zoom);
}

void draw_watching(State& state, Canvas& canvas, int seat, int own, int shown) {
    // an invasion's end card has the screen for its moment
    if (own < 0 || state.seen.invasion.phase == InvasionPhase::over) {
        return;
    }
    if (shown == own) {
        const float zoom = std::min(canvas.zoom, 1.6f);
        const float ui_zoom = canvas.zoom;
        canvas.zoom = 1;
        draw_computer_plays(state, canvas, own, 22 * zoom, zoom);
        canvas.zoom = ui_zoom;
        return;
    }
    // whom, between the bumpers that change it: grown by the UI size about the screen's middle, as
    // one line, and short enough for the gap between a party game's top corners
    const float zoom = std::min(canvas.zoom, 1.6f);
    const float ui_zoom = canvas.zoom;
    canvas.zoom = 1;
    const float scale = 0.7f * zoom;
    const float left = prompt_words_width(canvas, seat, "{spin_left}", scale);
    const float right = prompt_words_width(canvas, seat, "{spin_right}", scale);
    const float name = std::min(text_width(Font::text, player_name(state, shown)) * scale, 100.0f * zoom);
    const float badge = (badge_width(BadgeFamily::big) + 6) * zoom;
    const float gap = 8 * zoom;
    const float width = left + gap + badge + name + gap + right;
    // a course's clock is at the top middle; the party games keep it free
    // in the goal, its scores are under the clock: the bottom then
    const bool goal_scores = through_for_now(state.seen, own);
    const float x = 320 - width / 2;
    const float y = state.seen.screen != Screen::stage ? 22 * zoom : goal_scores ? 480 - 90 * zoom : 120 + 45 * zoom;
    draw_fill(canvas, x - gap, y - 15 * zoom, width + 2 * gap, 30 * zoom, {0, 0, 0, 0.55f});
    draw_prompt_words(canvas, seat, "{spin_left}", x, y, Align::left_centre, {1, 1, 1, 1}, scale);
    draw_badge_name(state, canvas, shown, x + left + gap, y, zoom, badge + name);
    draw_prompt_words(canvas, seat, "{spin_right}", x + width, y, Align::right_centre, {1, 1, 1, 1}, scale);
    draw_computer_plays(state, canvas, own, y + 30 * zoom, zoom);
    canvas.zoom = ui_zoom;
}

void draw_corner_badges(State& state, Canvas& canvas) {
    const float ui_zoom = canvas.zoom;
    const Zoom about = canvas.zoom_about;
    for (std::size_t c = 0; c < state.view.corners.size(); ++c) {
        const CornerView& corner = state.view.corners[c];
        std::copy(corner.rect.begin(), corner.rect.end(), canvas.rect);
        // a dark edge two pixels wide, all round
        const float across = std::max(corner.rect[2] * static_cast<float>(canvas.renderer.width), 1.0f);
        const float down = std::max(corner.rect[3] * static_cast<float>(canvas.renderer.height), 1.0f);
        const float edge_x = 2 * 640 / across, edge_y = 2 * 480 / down;
        const Colour dark = {0, 0, 0, 0.85f};
        canvas.zoom = 1;
        draw_fill(canvas, 0, 0, 640, edge_y, dark);
        canvas.frame.sprites.back().stretch = true;
        draw_fill(canvas, 0, 480 - edge_y, 640, edge_y, dark);
        canvas.frame.sprites.back().stretch = true;
        draw_fill(canvas, 0, 0, edge_x, 480, dark);
        canvas.frame.sprites.back().stretch = true;
        draw_fill(canvas, 640 - edge_x, 0, edge_x, 480, dark);
        canvas.frame.sprites.back().stretch = true;
        // the badge and name, top left, as big as they'd be on the view under it
        canvas.anchor = -1;
        canvas.seat = state.watch.corner_seats[c];
        const float grow = 0.8f * std::min(state.settings.ui_scale, 1.5f) / corner_part;
        draw_fill(canvas, 0, 0, 640, 30 * grow, {0, 0, 0, 0.45f});
        canvas.frame.sprites.back().stretch = true;
        draw_badge_name(state, canvas, corner.player, 8 * grow, 15 * grow, grow, 600);
        canvas.anchor = 0;
    }
    canvas.zoom = ui_zoom;
    canvas.zoom_about = about;
}

void send_watch_seat(State& state, int seat, bool watch) {
    std::vector<Command>& commands = state.commands[static_cast<std::size_t>(seat)];
    if (commands.size() < 16) {
        commands.push_back({CommandKind::watch, static_cast<std::uint8_t>(watch), 0});
    }
}

void send_watch(State& state, bool watch) {
    for (int seat = 0; seat < state.session.seats; ++seat) {
        send_watch_seat(state, seat, watch);
    }
}

bool watching_here(const State& state) {
    for (int seat = 0; seat < state.session.seats; ++seat) {
        const int slot = session_slot(state.session, seat);
        if (slot >= 0 && state.world.players[slot].watching && !state.world.players[slot].play_soon) {
            return true;
        }
    }
    return false;
}

bool others_play_there(const State& state) {
    const World& world = state.world;
    for (int i = 0; i < max_players; ++i) {
        bool mine = false;
        for (int seat = 0; seat < state.session.seats; ++seat) {
            mine = mine || session_slot(state.session, seat) == i;
        }
        if (!mine && plays(world.players[i]) && !is_invader(world, i)) {
            return true;
        }
    }
    return false;
}
