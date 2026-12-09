#include "screens/names.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "party.hpp"
#include "render/sprite_frame.hpp"
#include "screens/player_badge.hpp"
#include "screens/rush_hud.hpp"
#include "state.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <array>
#include <cmath>

// a name's colour, the ball's
static Colour ball_colour(int colour) {
    static const Colour colours[ball_colours] = {rgb(255, 110, 100), rgb(110, 160, 255), rgb(255, 235, 90),
                                                 rgb(110, 230, 120), rgb(215, 130, 255), rgb(120, 235, 240),
                                                 rgb(255, 170, 90),  rgb(150, 130, 255), rgb(255, 120, 200),
                                                 rgb(190, 240, 90)};
    return colours[std::clamp(colour, 0, ball_colours - 1)];
}

// a name over a ball, laid out before any is drawn
struct NameTag {
    int player = 0;
    float away = 0;      // from the camera
    float x = 0, y = 0;  // the middle of its bottom
    float scale = 1;     // of the words
    float width = 0, height = 0;
    float alpha = 1;
};

inline constexpr float faded = 0.4f; // a name that can't get clear

struct Box {
    float left, top, right, bottom;
};

static bool overlap(const Box& a, const Box& b) {
    return a.left < b.right && b.left < a.right && a.top < b.bottom && b.top < a.bottom;
}

static Box tag_box(const NameTag& tag) {
    static constexpr float margin = 2;
    return {tag.x - tag.width / 2 - margin, tag.y - tag.height - margin, tag.x + tag.width / 2 + margin,
            tag.y + margin};
}

// where the HUD is, roughly, in the canvas' 640x480 as the names see it (left, top, right: what
// is seen of it), grown with the UI scale as the HUD does. `k` is the race HUD's size in a split view
struct HudBoxes {
    std::array<Box, 5> boxes;
    int count = 0;
};

// the view's own FALL OUT across the middle (stage_hud.cpp)
static bool fall_out_shown(const World& world, int player) {
    for (const Ball& ball : world.balls) {
        if (ball.used && ball.player == player && ball.fell_out && ball.state == BallState::play) {
            return true;
        }
    }
    return world.end == StageEnd::fall_out;
}

static HudBoxes hud_boxes(const World& world, int player, float left, float top, float right, float k, bool whole,
                          float zoom) {
    HudBoxes hud;
    const auto add = [&](float x0, float y0, float x1, float y1) { hud.boxes[hud.count++] = {x0, y0, x1, y1}; };
    switch (world.screen) {
    case Screen::race:
    case Screen::boat:
    case Screen::shot:
        // laps and times at the left, place and speed at the right, the clock in the middle of a whole screen
        add(left, top, left + 155 * k * zoom, top + 80 * k * zoom);
        add(right - 95 * k * zoom, top, right, top + 80 * k * zoom);
        if (whole) {
            add(320 - 90 * zoom, top, 320 + 90 * zoom, top + 100 * zoom);
        }
        break;
    case Screen::stage:
        // the clock, the score's corner and the other
        add(320 - 80 * zoom, top, 320 + 80 * zoom, 118 * zoom);
        add(left, top, left + 200 * zoom, 80 * zoom);
        add(right - 200 * zoom, top, right, 80 * zoom);
        // Rush and Race: the board, a line a player (rush_hud.cpp)
        if (tries_freely(world)) {
            int here = 0;
            for (const Player& player : world.players) {
                here += player.here;
            }
            add(right - 216 * zoom, top, right, 18 + static_cast<float>(here) * (here <= 4 ? 30.0f : 24.0f) * zoom);
        }
        if (fall_out_shown(world, player)) {
            add(320 - 270 * zoom, 232 - 36 * zoom, 320 + 270 * zoom, 232 + 36 * zoom);
        }
        break;
    case Screen::bowling:
    case Screen::menu:
        break;
    default:
        add(left, top, left + 200 * zoom, 90 * zoom);
        add(right - 200 * zoom, top, right, 90 * zoom);
        break;
    }
    return hud;
}

static void draw_tag(const State& state, Canvas& canvas, const NameTag& tag) {
    const Player& owner = state.view.current.players[tag.player];
    const float zoom = canvas.zoom_about == Zoom::own ? canvas.zoom : 1;
    const float badge_size = tag.scale * 1.25f;
    const float badge = (badge_width(BadgeFamily::big) * badge_size + 4 * tag.scale) * zoom;
    const std::string name = player_name(state, tag.player);
    const float name_width = text_width(Font::text, name) * tag.scale * zoom;
    // the badge, then the name, the two centred; each grows with the UI scale about its x
    Look look;
    look.x = tag.x;
    look.y = tag.y;
    look.align = Align::centre_bottom;
    look.scale_x = look.scale_y = tag.scale;
    Look mark = look;
    mark.x -= (badge + name_width) / 2;
    mark.y -= 2 * tag.scale * zoom;
    mark.align = Align::left_bottom;
    mark.scale_x = mark.scale_y = badge_size;
    mark.colour.a = tag.alpha;
    draw_player_badge(canvas, BadgeFamily::big, tag.player, owner.ball_colour, mark);
    look.x += badge / 2;
    look.x += 2;
    look.y += 2;
    look.colour = {0, 0, 0, 0.8f * tag.alpha};
    draw_text(canvas, Font::text, name, look);
    look.x -= 2;
    look.y -= 2;
    look.colour = ball_colour(owner.ball_colour);
    look.colour.a = tag.alpha;
    draw_text(canvas, Font::text, name, look);
}

// nearest first, each tag moves up off those placed before it and off your own ball, or down off the
// HUD; one that would have to go far, or can't get clear, stays put and fades: it's the farther one
static void lay_out_tags(std::array<NameTag, max_players>& tags, int count, const Box* own, const HudBoxes& hud) {
    for (int i = 1; i < count; ++i) {
        for (int k = i; k > 0 && (tags[k].away < tags[k - 1].away ||
                                  (tags[k].away == tags[k - 1].away && tags[k].player < tags[k - 1].player));
             --k) {
            std::swap(tags[k], tags[k - 1]);
        }
    }
    const auto on_hud = [&](const Box& box) {
        for (int k = 0; k < hud.count; ++k) {
            if (overlap(box, hud.boxes[k])) {
                return k;
            }
        }
        return -1;
    };
    std::array<Box, max_players + 1> placed{};
    int placed_count = 0;
    if (own) {
        placed[placed_count++] = *own;
    }
    for (int i = 0; i < count; ++i) {
        NameTag& tag = tags[i];
        const float start = tag.y;
        // below the HUD, nearer its ball than not
        for (int tries = 0, k = on_hud(tag_box(tag)); k >= 0 && tries < hud.count; ++tries, k = on_hud(tag_box(tag))) {
            tag.y += hud.boxes[k].bottom - tag_box(tag).top;
        }
        const float pushed = tag.y - start;
        bool moved = true;
        for (int tries = 0; moved && tries < max_players + 1; ++tries) {
            moved = false;
            for (int k = 0; k < placed_count; ++k) {
                const Box box = tag_box(tag);
                if (overlap(box, placed[k])) {
                    tag.y -= box.bottom - placed[k].top;
                    moved = true;
                }
            }
        }
        if (moved || pushed > tag.height * 4 || start + pushed - tag.y > tag.height * 3.5f ||
            on_hud(tag_box(tag)) >= 0) {
            // faded where it was; hidden if a nearer one's name (faded or not) or the HUD is there,
            // so no two names ever cover each other
            tag.y = start;
            tag.alpha = on_hud(tag_box(tag)) >= 0 ? 0 : faded;
            for (int k = own ? 1 : 0; k < placed_count; ++k) {
                tag.alpha = overlap(tag_box(tag), placed[k]) ? 0 : tag.alpha;
            }
            if (tag.alpha <= 0) {
                continue;
            }
        }
        placed[placed_count++] = tag_box(tag);
    }
}

void draw_names(const State& state, Canvas& canvas, const Scene& scene, int player, float alpha) {
    const float width = scene.rect[2] * static_cast<float>(canvas.renderer.width);
    const float height = scene.rect[3] * static_cast<float>(canvas.renderer.height);
    const SpriteFrame frame = sprite_frame(static_cast<int>(width), static_cast<int>(height));
    const float half_up = std::tan(scene.fov_y * 3.14159265f / 360);
    const float half_across = half_up * width / height;
    // what is seen of the 640x480 screen and past it
    const float right = 320 + width / frame.scale / 2, left = 640 - right;
    const float bottom = 240 + height / frame.scale / 2, top = 480 - bottom;
    const World& seen = state.view.current;
    if (rush_show_up(seen)) {
        return; // the standings have the screen
    }
    const float zoom = canvas.zoom_about == Zoom::own ? canvas.zoom : 1;
    // a point of the world on the screen, or false if it is behind
    const auto on_screen = [&](const Ball& ball, const Ball& before, float rise, float& x, float& y, float& away) {
        const bool jumped = !before.used || length(ball.pos - before.pos) > 4;
        const Vec3 pos = jumped ? ball.pos : before.pos + (ball.pos - before.pos) * alpha;
        const Vec3 at = transform_point(scene.camera, {pos.x, pos.y + rise, pos.z});
        away = -at.z;
        const float depth = std::max(std::abs(away), 0.01f);
        x = at.x / (depth * half_across);
        y = at.y / (depth * half_up);
        return away > 0.2f;
    };

    std::array<NameTag, max_players> tags{};
    int count = 0;
    Box own_box{};
    bool own_seen = false;
    for (int i = 0; i < max_balls; ++i) {
        const Ball& ball = seen.balls[i];
        const Ball& before = state.view.previous.balls[i];
        // your own ball: names keep off it
        if (ball.used && ball.player == player && !own_seen && ball.state != BallState::waiting && !ball.fell_out) {
            float x, y, away;
            if (on_screen(ball, before, 0, x, y, away)) {
                const float r = ball_radius / (away * half_up) * (bottom - 240);
                const float cx = 320 + x * (right - 320), cy = 240 - y * (bottom - 240);
                own_box = {cx - r, cy - r, cx + r, cy + r};
                own_seen = true;
            }
            continue;
        }
        // multi ball: one name a player, over the first
        if (!ball.used || ball.player == player || ball.state == BallState::waiting || ball.fell_out ||
            find_ball(seen, ball.player) != &ball) {
            continue;
        }
        // a lane each: only the one being watched, who is someone else
        if (seen.screen == Screen::bowling && ball.player != watched_bowler(seen, player)) {
            continue;
        }
        const Player& owner = seen.players[ball.player];
        if (!owner.here) {
            continue; // the computer's, in a race
        }
        float x, y, away;
        const bool ahead = on_screen(ball, before, ball_radius + 0.25f, x, y, away);

        // ahead and on the screen: the name, laid out with the rest
        if (ahead && std::abs(x) < 0.97f && y > -0.95f && y < 1.05f && count < max_players) {
            NameTag& tag = tags[count++];
            tag.player = ball.player;
            tag.away = away;
            tag.x = 320 + x * (right - 320);
            tag.y = std::max(240 - y * (bottom - 240), top + 20);
            tag.scale = std::clamp(5 / away, 0.4f, 0.75f);
            const float badge_size = tag.scale * 1.25f;
            const float badge = (badge_width(BadgeFamily::big) * badge_size + 4 * tag.scale) * zoom;
            tag.width = badge + text_width(Font::text, player_name(state, ball.player)) * tag.scale * zoom;
            tag.height = std::max(line_height(Font::text) * tag.scale,
                                  (badge_height(BadgeFamily::big) + 2) * badge_size) * zoom;
            continue;
        }

        // an arrow at the edge and the monkey's face by it
        if (away <= 0.2f) {
            y = std::min(y, -std::abs(x)); // behind: along the bottom
        }
        const Colour colour = ball_colour(owner.ball_colour);
        const float far = std::max({std::abs(x), std::abs(y), 0.01f});
        x /= far;
        y /= far;
        const float edge_x = 320 + x * (right - 320 - 40), edge_y = 240 - y * (bottom - 240 - 74);
        Look arrow;
        arrow.x = std::clamp(edge_x, left + 26, right - 26);
        arrow.y = edge_y;
        arrow.align = Align::centre;
        arrow.scale_x = arrow.scale_y = 1.3f;
        arrow.turn = std::atan2(x, y) * 180 / 3.14159265f;
        arrow.colour = colour;
        draw_bitmap(canvas, bmp_how_cont_arrow, arrow);
        Look face;
        face.x = arrow.x - x * 26;
        face.y = arrow.y + y * 22;
        face.align = Align::centre;
        face.scale_x = 0.26f;
        face.scale_y = 0.17f;
        draw_bitmap(canvas, monkey_face(owner.monkey), face);
    }

    // the race HUD keeps the original's size in a split view
    const float window_width = static_cast<float>(std::max(canvas.renderer.width, 1));
    const float window_height = static_cast<float>(std::max(canvas.renderer.height, 1));
    const float k = std::min(window_width / 640, window_height / 480) / std::min(width / 640, height / 480);
    const HudBoxes hud = hud_boxes(seen, player, left, top, right, k, scene.rect[3] > 0.75f, canvas.zoom);
    lay_out_tags(tags, count, own_seen ? &own_box : nullptr, hud);
    // the farthest first, so the nearer are on top
    for (int i = count - 1; i >= 0; --i) {
        draw_tag(state, canvas, tags[i]);
    }
}
