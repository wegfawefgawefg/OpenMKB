// decomp: bil_draw_hud, bil_draw_hud_text (mini_billiards_4.c)
#include "screens/billiards_hud.hpp"

#include "render/sprite_frame.hpp"
#include "screens/player_badge.hpp"
#include "screens/target_hud.hpp"
#include "screens/text.hpp"
#include "screens/turn_countdown.hpp"
#include "screens/ui.hpp"

#include <algorithm>
#include <string>

static const Colour white = rgb(255, 255, 255);
static const Colour shot_green = rgb(0x80, 0xFF, 0x80);
static const Colour foul_yellow = rgb(255, 255, 0);
static const Colour foul_pink = rgb(0xFF, 0x80, 0x80);

// the computer, and in game 2's Japan nine-ball the computers in empty seats, are COM
static std::string shooter_name(const World& world, int shooter) {
    const bool cpu = shooter == computer || (shooter < max_players && !plays(world.players[shooter]));
    return cpu ? "COM" : std::to_string(shooter + 1) + "P";
}

// a side's players: "1P", "1P 3P", ... with the computer as COM
static std::string side_name(const World& world, int team) {
    const Billiards& billiards = world.billiards;
    std::string words;
    for (int i = 0; i < max_shooters; ++i) {
        const Shooter& shooter = billiards.shooters[i];
        if (shooter.in && shooter.team == team) {
            words += (words.empty() ? "" : " ") + shooter_name(world, i);
        }
    }
    return words;
}

// a cell of a sheet of cells
static void draw_cell(Canvas& canvas, Bitmap bitmap, int columns, int rows, int cell, Look look) {
    const Picture picture = find_picture(canvas, bitmap);
    if (picture.width == 0) {
        return;
    }
    const float w = static_cast<float>(picture.width) / static_cast<float>(columns);
    const float h = static_cast<float>(picture.height) / static_cast<float>(rows);
    draw_bitmap_part(canvas, bitmap, {static_cast<float>(cell % columns) * w, static_cast<float>(cell / columns) * h, w, h},
                     look);
}

// whose go: the shared 1P to 8P and COM badges
static void draw_tag(Canvas& canvas, const World& world, int shooter, float x, float y) {
    const int colour = shooter < max_players ? world.players[shooter].ball_colour : 0;
    if (shooter >= max_players) {
        draw_player_badge(canvas, BadgeFamily::big, badge_computer, colour, {.x = x, .y = y});
        return;
    }
    const bool cpu = shooter == computer || !plays(world.players[shooter]);
    draw_player_badge(canvas, BadgeFamily::big, cpu ? badge_computer : shooter, colour, {.x = x, .y = y});
}

// top left: whose go, the ball to hit, and the balls that are down. decomp: bil_draw_hud
static void draw_balls(Canvas& canvas, const World& world, int who) {
    const Billiards& billiards = world.billiards;
    if (!billiards.together) {
        draw_tag(canvas, world, who, 16, 10);
        if (billiards.game == Game::two && billiards.target > 0) {
            // game 2's sheet has all fifteen, five a row. decomp2: bil_draw_hud (bil_nextball)
            draw_cell(canvas, bmp_bil_nextball, 5, 3, billiards.target - 1, {.x = 16, .y = 28});
            draw_cell(canvas, bmp_bil_moji2, 1, 4, 1, {.x = 36, .y = 70, .align = Align::centre_top,
                                                         .scale_x = 0.6f, .scale_y = 0.6f});
        } else if (billiards.target > numbered_balls) {
            draw_words(canvas, std::to_string(billiards.target), 36, 50, Align::centre, white, 0.8f);
            draw_cell(canvas, bmp_bil_moji2, 1, 4, 1, {.x = 36, .y = 70, .align = Align::centre_top,
                                                         .scale_x = 0.6f, .scale_y = 0.6f});
        } else if (billiards.target > 0) {
            draw_cell(canvas, bmp_bil_nextball, 5, 2, billiards.target - 1, {.x = 16, .y = 28});
            draw_cell(canvas, bmp_bil_moji2, 1, 4, 1, {.x = 36, .y = 70, .align = Align::centre_top,
                                                         .scale_x = 0.6f, .scale_y = 0.6f});
        }
    }
    const float left = billiards.together ? 16.0f : 62.0f;
    if (billiards.numbered > numbered_balls) {
        // game 2's frame of three rows of five, the balls still on the table dimmed. decomp2: bil_draw_hud
        const auto frame = static_cast<Bitmap>(bank_bil2 << 8 | 0);  // bil_kiwaku_mini2
        const auto balls = static_cast<Bitmap>(bank_bil2 << 8 | 16); // bil_miniball2
        draw_bitmap(canvas, frame, {.x = left + 19, .y = 28, .scale_x = 1.05f, .scale_y = 1.42f}); // round three rows
        for (int n = 1; n <= billiards.numbered && n <= most_numbered; ++n) {
            const TableBall& ball = billiards.balls[n];
            const bool down = ball.state != 1;
            if (down && ball.pocketed && (world.tick & 15) < 7) {
                continue;
            }
            const auto x = static_cast<float>((n - 1) % 5), v = static_cast<float>((n - 1) / 5);
            draw_cell(canvas, balls, 5, 3, n - 1,
                      {.x = left + 37 + 21 * x, .y = 32 + 21 * v, .scale_x = 0.8333333f, .scale_y = 0.8333333f,
                       .colour = down ? rgb(255, 255, 255) : rgb(128, 128, 128, 0.4f)});
        }
        return;
    }
    if (billiards.numbered == numbered_balls) {
        draw_bitmap(canvas, bmp_bil_kiwaku_mini, {.x = left, .y = 34, .scale_x = 146.0f / 112.0f, .scale_y = 0.8f});
    }
    // the disc's row has the 1 to 9: game 2's racks of 15 go without it
    for (int n = 1; n < numbered_balls && billiards.numbered == numbered_balls; ++n) {
        const TableBall& ball = billiards.balls[n];
        const bool down = ball.state != 1;
        if (down && ball.pocketed && (world.tick & 15) < 7) {
            continue; // went down this shot: it blinks
        }
        draw_cell(canvas, bmp_bil_miniball, 5, 2, n - 1,
                  {.x = left + 13 + 17.0f * static_cast<float>(n - 1), .y = 47, .align = Align::centre,
                   .scale_x = 0.7f, .scale_y = 0.7f,
                   .colour = down ? rgb(255, 255, 255) : rgb(128, 128, 128, 0.4f)});
    }
}

// top middle: the two sides and their racks
static void draw_score(Canvas& canvas, const World& world) {
    const Billiards& billiards = world.billiards;
    const std::string left = side_name(world, 0), right = side_name(world, 1);
    // game 2's Japan nine-ball and rotation keep points
    const bool points = billiards.rule == PoolRule::japan_nine || billiards.rule == PoolRule::rotation;
    const std::string a = std::to_string(points ? billiards.team_points[0] : billiards.team_racks[0]);
    const std::string b = std::to_string(points ? billiards.team_points[1] : billiards.team_racks[1]);
    draw_text(canvas, Font::num_22x22, a + "-" + b, {.x = 320, .y = 16, .align = Align::centre_top, .scale_x = 0.8f,
                                                      .scale_y = 0.8f});
    const float half = text_width(Font::num_22x22, a + "-" + b) * 0.4f + 6;
    const Colour up = shot_green;
    draw_words_fit(canvas, left, 320 - half, 26, Align::right_centre, billiards.up_team == 0 ? up : white, 0.6f,
                   96 - half);
    draw_words_fit(canvas, right, 320 + half, 26, Align::left_centre, billiards.up_team == 1 ? up : white, 0.6f,
                   96 - half);
    std::string under = "Race to " + std::to_string(billiards_racks_to_win(world));
    if (billiards.rule == PoolRule::japan_nine) {
        under = "Rack " + std::to_string(std::min(billiards.racks_played + 1, 1 + 2 * world.billiards_rules.racks)) +
                " of " + std::to_string(1 + 2 * world.billiards_rules.racks);
    } else if (billiards.rule == PoolRule::rotation) {
        under = "Past 60 wins the rack";
    } else if (billiards.rule == PoolRule::eight && billiards.solids_team < 2) {
        under = std::string(billiards.solids_team == billiards.up_team ? "Solids" : "Stripes") + "  " + under;
    }
    draw_words(canvas, under, 320, 44, Align::centre_top, white, 0.45f);
}

// all at once: everyone's points down the right
static void draw_points(Canvas& canvas, const World& world) {
    const Billiards& billiards = world.billiards;
    std::array<int, max_shooters> order{};
    const int count = billiards_standings(world, order);
    float y = 16;
    for (int i = 0; i < count; ++i) {
        const int who = order[static_cast<std::size_t>(i)];
        const Shooter& shooter = billiards.shooters[who];
        const bool ready = billiards.phase == PoolPhase::aim &&
                           (shooter.state == CueState::ready || (!billiards.together && who == billiards.up));
        draw_words(canvas, shooter_name(world, who), 540, y, Align::left_top, ready ? shot_green : white, 0.6f);
        draw_text(canvas, Font::num_22x22, std::to_string(shooter.points), {.x = 624, .y = y, .align = Align::right_top,
                                                                             .scale_x = 0.8f, .scale_y = 0.8f});
        y += 22;
    }
    if (!billiards.together) {
        const int racks = 1 + 2 * world.billiards_rules.racks;
        draw_words(canvas, "Rack " + std::to_string(std::min(billiards.racks_played + 1, racks)) + " of " +
                               std::to_string(racks), 624, y + 4, Align::right_top, white, 0.45f);
        return;
    }
    if (billiards.phase == PoolPhase::aim && billiards.steps > 60 * 5) {
        const int left = std::max(0, (together_aim_steps - billiards.steps) / 60);
        draw_text(canvas, Font::num_22x22, std::to_string(left), {.x = 320, .y = 16, .align = Align::centre_top});
    }
}

// above the shot line: the gauge, its curve and where the tip meets the ball. decomp: bil_draw_hud states 17, 18
static void draw_power(Canvas& canvas, const Shooter& shooter) {
    const float x = 436, y = 360;
    draw_cell(canvas, bmp_bil_moji2, 1, 4, 3, {.x = x, .y = y - 18, .scale_x = 0.8f, .scale_y = 0.8f});
    draw_cell(canvas, bmp_bil_moji2, 1, 4, shooter.power_shot ? 2 : 0, {.x = x + 64, .y = y - 18, .scale_x = 0.8f,
                                                                          .scale_y = 0.8f,
                                                                          .colour = shooter.power_shot ? foul_pink : white});
    draw_bitmap(canvas, bmp_bil_power_kiwaku, {.x = x, .y = y, .scale_x = 0.8f});
    const Bitmap bar = shooter.power_shot ? bmp_bil_power_gauge_hrd : bmp_bil_power_gauge_nml;
    const Picture picture = find_picture(canvas, bar);
    // it fills and drains between steps too
    const float moving = shooter.state == CueState::power ? shooter.power_step * canvas.part : 0;
    const float part = std::clamp(shooter.power + moving, 0.0f, 1.0f);
    if (picture.width > 0) {
        draw_bitmap_part(canvas, bar, {0, 0, static_cast<float>(picture.width) * part, static_cast<float>(picture.height)},
                         {.x = x + 3, .y = y + 8, .scale_x = 0.8f});
    }
    // a banana a fifteenth. decomp: bil_draw_hud power pips
    const float whole = part * 15;
    for (int i = 0; i < 15 && static_cast<float>(i) < whole; ++i) {
        const float left = whole - static_cast<float>(i);
        const float size = left >= 1 ? 1.0f : left;
        if (size < 0.1f) {
            break;
        }
        draw_bitmap(canvas, bmp_bil_power_gauge_banana, {.x = x + 10 + 11.2f * static_cast<float>(i), .y = y + 16,
                                                         .align = Align::centre, .scale_x = size, .scale_y = size});
    }
    // the spin sight
    const float sx = x + 186 - 29, sy = y - 70;
    draw_bitmap(canvas, bmp_bil_kiwaku_sight, {.x = sx, .y = sy, .align = Align::centre, .scale_x = 0.8f,
                                               .scale_y = 0.8f});
    const bool two = canvas.bil2;
    canvas.bil2 = false; // game 2's sheet has no cue ball: game 1's
    draw_cell(canvas, bmp_bil_nextball, 5, 2, 9, {.x = sx, .y = sy, .align = Align::centre});
    canvas.bil2 = two;
    const float r = 20 / 0.2f;
    draw_bitmap(canvas, bmp_com_white_mask8x8, {.x = sx + shooter.spin_x * r, .y = sy - (shooter.spin_y - 0.03f) * r,
                                                .align = Align::centre, .colour = rgb(255, 40, 40)});
}

static void draw_banner(Canvas& canvas, const std::string& text, float y, Colour colour, float scale) {
    const float most = 600;
    const float width = text_width(Font::asc_72x64, text) * scale;
    const float fit = width > most ? scale * most / width : scale;
    draw_text(canvas, Font::asc_72x64, text, {.x = 320, .y = y, .align = Align::centre, .scale_x = fit, .scale_y = fit,
                                              .colour = colour});
}

// the racks so far, or the results. decomp: bil_draw_hud_text states 24, 25
static void draw_table(Canvas& canvas, const World& world, const char* title) {
    const Billiards& billiards = world.billiards;
    canvas.group_x = 320; // the table grows about the middle as one, no bigger than at 100%
    canvas.group_y = 240;
    const float zoom = canvas.zoom;
    canvas.zoom = std::min(zoom, 1.0f);
    draw_text(canvas, Font::asc_32x32, title, {.x = 320, .y = 60, .align = Align::centre});
    std::array<int, max_shooters> order{};
    const int count = billiards_standings(world, order);
    const bool each = billiards.together || sides_each(billiards);
    if (!each) {
        for (int team = 0; team < 2; ++team) {
            const float x = team == 0 ? 180.0f : 460.0f;
            draw_words_fit(canvas, side_name(world, team), x, 130, Align::centre, white, 0.8f, 250);
            draw_text(canvas, Font::num_26x38, std::to_string(billiards.team_racks[static_cast<std::size_t>(team)]),
                      {.x = x, .y = 190, .align = Align::centre});
        }
        draw_words(canvas, "Race to " + std::to_string(billiards_racks_to_win(world)), 320, 190, Align::centre, white, 0.6f);
    }
    // everyone: balls in, 9s, fouls
    const float top = billiards.together ? 110.0f : each ? 124.0f : 250.0f;
    const float row = each ? 34.0f : 24.0f;
    const float scale = each ? 0.7f : 0.55f;
    draw_words(canvas, each ? "Points" : "Balls", 400, top - row, Align::centre, white, scale * 0.8f);
    draw_words(canvas, "9s", 480, top - row, Align::centre, white, scale * 0.8f);
    draw_words(canvas, "Fouls", 560, top - row, Align::centre, white, scale * 0.8f);
    for (int i = 0; i < count; ++i) {
        const int who = order[static_cast<std::size_t>(i)];
        const Shooter& shooter = billiards.shooters[who];
        const float y = top + row * static_cast<float>(i);
        draw_words(canvas, shooter_name(world, who), 120, y, Align::left_centre, white, scale);
        draw_words(canvas, std::to_string(each ? shooter.points : shooter.pocketed), 400, y, Align::centre,
                   white, scale);
        draw_words(canvas, std::to_string(shooter.racks), 480, y, Align::centre, white, scale);
        draw_words(canvas, std::to_string(shooter.fouls), 560, y, Align::centre, white, scale);
    }
    canvas.group_x = canvas.group_y = -1;
    canvas.zoom = zoom;
}

static void draw_hud(Canvas& canvas, const World& world, int player);

// the lag: a gauge for each side's player until they let go, left and right. decomp2: bil_draw_hud state 9
static void draw_lag(Canvas& canvas, const World& world) {
    const Billiards& billiards = world.billiards;
    const auto box = static_cast<Bitmap>(bank_bil2 << 8 | 6);     // bil_kiwaku_sight
    const auto moji = static_cast<Bitmap>(bank_bil2 << 8 | 7);    // bil_moji: NORMAL, NEXT S/, HARD SET, SHOT
    const auto banana = static_cast<Bitmap>(bank_bil2 << 8 | 10); // bil_power_gauge_banana
    const auto bar = static_cast<Bitmap>(bank_bil2 << 8 | 12);    // bil_power_gauge_nml
    const auto frame = static_cast<Bitmap>(bank_bil2 << 8 | 13);  // bil_power_kiwaku
    const auto labels = static_cast<Bitmap>(bank_bil2 << 8 | 15); // bil_player: 1P 2P 3P 4P COM, four colours
    const Colour yellow = rgb(240, 228, 124);
    for (int side = 0; side < 2; ++side) {
        const int who = lag_shooter(billiards, side);
        if (who < 0 || billiards.shooters[who].shot) {
            continue;
        }
        const Shooter& shooter = billiards.shooters[who];
        const float x = side == 0 ? 8 : 324;
        canvas.group_x = x; // the gauge grows as one about its own side (it reaches over a third's edge)
        canvas.group_y = 19;
        const float moving = billiards.steps >= 30 ? shooter.power_step * canvas.part : 0;
        const float part = std::clamp(shooter.power + moving, 0.0f, 1.0f);
        // the box the ball sits in: game 2's ape turning in its ball is 3D (view/billiards_view.cpp
        // draw_lag_spin_balls); game 1's lag has the cue ball's picture
        draw_bitmap(canvas, box, {.x = x, .y = 19});
        const bool two = canvas.bil2;
        if (!two) {
            draw_cell(canvas, bmp_bil_nextball, 5, 2, 9, {.x = x + 36, .y = 51, .align = Align::centre});
        }
        draw_bitmap(canvas, frame, {.x = x + 76, .y = 43});
        const Picture picture = find_picture(canvas, bar);
        if (picture.width > 0) {
            draw_bitmap_part(canvas, bar, {0, 0, static_cast<float>(picture.width) * part, static_cast<float>(picture.height)},
                             {.x = x + 82, .y = 49});
        }
        // a banana a fifteenth, the last one as big as its share
        const float whole = 15 * part;
        for (int n = 0; static_cast<float>(n) < whole; ++n) {
            const float size = std::min(whole - static_cast<float>(n), 1.0f);
            if (size < 0.1f) {
                break;
            }
            draw_bitmap(canvas, banana, {.x = x + 92 + 14 * static_cast<float>(n), .y = 54, .align = Align::centre,
                                         .scale_x = size, .scale_y = size});
        }
        // NORMAL SHOT over the gauge, and whose it is: the side's colour, red then blue
        draw_bitmap_part(canvas, moji, {0, 0, 76, 16}, {.x = x + 179, .y = 23, .colour = yellow});
        draw_bitmap_part(canvas, moji, {0, 48, 50, 16}, {.x = x + 258, .y = 23, .colour = yellow});
        const bool cpu = who == computer || (who < max_players && !plays(world.players[who]));
        if (cpu || who < 4) {
            const float column = cpu ? 4.0f : static_cast<float>(who);
            const float row = cpu || side == 1 ? 1.0f : 2.0f;
            draw_bitmap_part(canvas, labels, {28 * column, 16 * row, 28, 16}, {.x = x + 76, .y = 23});
        } else {
            draw_words_fit(canvas, shooter_name(world, who), x + 76, 23, Align::left_top, white, 0.5f, 100);
        }
        canvas.group_x = canvas.group_y = -1;
    }
}

// who breaks, or DRAW. decomp2: bil_draw_hud_text states 12, 13
static void draw_breaker(Canvas& canvas, const World& world, const std::string& line) {
    const PoolRule rule = world.billiards.rule;
    const float y = rule == PoolRule::japan_nine || rule == PoolRule::rotation ? 384 : 416;
    // a long name squeezed into the screen with room to spare
    static constexpr float most = 600;
    const float width = text_width(Font::asc2_72x64, line) * 0.5f;
    const float squeeze = width > most ? most / width : 1;
    draw_text(canvas, Font::asc2_72x64, line, {.x = 320, .y = y, .align = Align::centre_top, .scale_x = 0.5f * squeeze,
                                               .scale_y = 0.5f, .colour = rgb(64, 223, 255)});
}

// the computer ladder's next match: which, and its rule. decomp2: bil_draw_hud_text state 8
static void draw_ladder_intro(Canvas& canvas, const World& world) {
    static const char* const matches[5] = {"FIRST MATCH", "FIRST MATCH", "SECOND MATCH", "THIRD MATCH", "FINAL MATCH"};
    static const char* const rules[5] = {"Eight-ball", "Eight-ball", "JAPAN Nine-ball", "US Nine-ball", "Rotation"};
    const int round = std::clamp<int>(world.billiards.ladder, 0, 4);
    draw_text(canvas, Font::asc2_72x64, matches[round], {.x = 320, .y = 32, .align = Align::centre_top, .scale_x = 0.75f,
                                                         .scale_y = 0.75f, .colour = rgb(0, 192, 255)});
    draw_text(canvas, Font::text2, rules[round], {.x = 320, .y = 400, .align = Align::centre_top,
                                                  .colour = rgb(64, 255, 64)});
}

// the replay's word, blinking, and what the shot was. decomp2: bil_draw_hud_text state 24
static void draw_replay(Canvas& canvas, const World& world) {
    const Billiards& billiards = world.billiards;
    if ((world.tick & 31) < 16) {
        draw_text(canvas, Font::asc2_72x64, "REPLAY", {.x = 608, .y = 32, .align = Align::right_top, .scale_x = 0.4f,
                                                       .scale_y = 0.4f, .colour = rgb(0, 255, 255)});
    }
    int c = static_cast<std::uint8_t>(world.tick << 4) + 128;
    c = c > 255 ? 511 - c : c;
    bool run_out = billiards.turn_changed == 0;
    for (int i = 1; i <= billiards.numbered && i <= most_numbered; ++i) {
        run_out = run_out && billiards.shot_end[static_cast<std::size_t>(i)].state != 1;
    }
    if (billiards.shot_count == 1) {
        draw_text(canvas, Font::asc2_72x64, "BREAK ACE", {.x = 576, .y = 448, .align = Align::right_bottom,
                                                          .scale_x = 0.75f, .scale_y = 0.75f,
                                                          .colour = rgb(c, c >> 1, c >> 2)});
    } else if (run_out) {
        draw_text(canvas, Font::asc2_72x64, "BREAK AND RUN]OUT", {.x = 576, .y = 448, .align = Align::right_bottom,
                                                                  .scale_x = 0.4f, .scale_y = 0.4f,
                                                                  .colour = rgb(c, c >> 2, c >> 4)});
    }
}

// white over the picture: out before the replay and before its end, back at once after each.
// decomp2: bil_shot_end and fn_6_2B810's start_screen_fade (out over 10, in over 4, each 3 shorter)
static void draw_replay_fade(Canvas& canvas, const World& world) {
    const Billiards& billiards = world.billiards;
    const float now = static_cast<float>(billiards.steps) + canvas.part;
    float white = 0;
    if (billiards.phase == PoolPhase::shot_end && billiards.replay_view == replay_waiting) {
        white = (now - 50) / 7;
    } else if (billiards.phase == PoolPhase::replay) {
        white = billiards.replay_view == 0 ? 1 - now : 0;
        white = std::max(white, (static_cast<float>(billiards.replay_frame - billiards.replay_end - 20) + canvas.part) / 7);
    } else if (billiards.phase == PoolPhase::rack_won && billiards.replay_view == replay_done) {
        white = 1 - now;
    }
    white = std::clamp(white, 0.0f, 1.0f);
    if (white <= 0) {
        return;
    }
    const float zoom = canvas.zoom;
    canvas.zoom = 1;
    draw_fill(canvas, 0, 0, 640, 480, rgb(255, 255, 255, white));
    canvas.frame.sprites.back().stretch = true;
    canvas.zoom = zoom;
}

// the lag's states show only their own. decomp2: bil_draw_hud, bil_draw_hud_text states 9-12
static void draw_lag_hud(Canvas& canvas, const World& world) {
    const Billiards& billiards = world.billiards;
    if (billiards.phase == PoolPhase::lag) {
        draw_lag(canvas, world);
        return;
    }
    if (billiards.phase != PoolPhase::lag_result) {
        return;
    }
    const int winner = lag_winner(billiards);
    if (winner < 0) {
        draw_breaker(canvas, world, "DRAW");
        return;
    }
    draw_breaker(canvas, world, shooter_name(world, lag_shooter(billiards, winner)) + " BREAK SHOT");
}

void draw_billiards_hud(Canvas& canvas, const World& world, int player) {
    canvas.bil2 = world.billiards.game == Game::two;
    draw_hud(canvas, world, player);
    canvas.bil2 = false;
    draw_replay_fade(canvas, world);
}

static void draw_hud(Canvas& canvas, const World& world, int player) {
    const Billiards& billiards = world.billiards;
    if (billiards.phase == PoolPhase::results) {
        draw_table(canvas, world, billiards.ladder == 5 ? "LADDER BEATEN" : "RESULTS");
        return;
    }
    if (billiards.phase == PoolPhase::rack_end) {
        draw_table(canvas, world, billiards.match_over ? "GAME" : "RACKS");
        if (billiards.ladder != 0 && billiards.ladder < 5) {
            draw_words(canvas, "Ladder round " + std::to_string(billiards.ladder) + " of 4", 320, 96, Align::centre,
                       white, 0.6f);
        }
        return;
    }
    if (in_lag(billiards)) {
        draw_lag_hud(canvas, world);
        return;
    }
    if (billiards.phase == PoolPhase::ladder_intro) {
        draw_ladder_intro(canvas, world);
        return;
    }
    if (billiards.phase == PoolPhase::replay) {
        draw_replay(canvas, world);
        return;
    }
    const int who = watched_shooter(world, player);
    const Shooter& shooter = billiards.shooters[who];
    // game 1's corners keep to the window's; game 2's 16:9 mode pivots its top left group about its
    // middle and the standings at their box (decomp2: mini_billiards_4.c, 20 + x and boxX + 24)
    const bool two = billiards.game == Game::two;
    canvas.anchor = two ? pivot_anchor(46) : -1;
    if (billiards.game == Game::one || billiards.phase != PoolPhase::rack_won) {
        draw_balls(canvas, world, who); // game 2 hides them as the rack is won. decomp2: bil_draw_hud
    }
    canvas.anchor = 0;
    if (billiards.together || sides_each(billiards)) {
        canvas.anchor = two ? pivot_anchor(560) : 1;
        draw_points(canvas, world);
        canvas.anchor = 0;
    } else {
        draw_score(canvas, world);
    }
    switch (billiards.phase) {
    case PoolPhase::aim: {
        std::string line;
        if (shooter.state == CueState::place && billiards.breaking && billiards.game == Game::two && !billiards.together) {
            draw_breaker(canvas, world, shooter_name(world, who) + " BREAK SHOT");
        } else if (shooter.state == CueState::place) {
            line = billiards.breaking ? shooter_name(world, who) + " BREAK SHOT" : shooter_name(world, who) + " FREE DROP";
        } else if (shooter.state == CueState::ready) {
            line = "WAITING FOR THE OTHERS";
        } else if (shooter.state == CueState::call) {
            line = "CALL THE POCKET";
        } else if (!billiards.together) {
            line = shooter_name(world, who) + " SHOT";
        }
        if (!line.empty()) {
            draw_target_text(canvas, 320, 448, line, shot_green, Align::centre_bottom);
        }
        if (shooter.state == CueState::power || shooter.state == CueState::stroke) {
            draw_power(canvas, shooter);
        }
        if (who < max_players) {
            draw_turn_countdown(canvas, world, who, 64);
        }
        break;
    }
    case PoolPhase::roll:
    case PoolPhase::shot_end:
        if (!billiards.together && (billiards.balls[0].state != 1 ||
                                    (billiards.first_hit != 0 && billiards.first_hit != billiards.target)) &&
            (world.tick & 31) < 15) {
            draw_text(canvas, Font::asc_72x64, "FOUL", {.x = 460, .y = 416, .scale_x = 0.5f, .scale_y = 0.5f,
                                                        .colour = foul_pink});
        }
        if (billiards.tricks != 0) {
            static const char* const names[3] = {"COMBINATION SHOT", "CANNON SHOT", "KISS SHOT"};
            float y = 440;
            for (int k = 0; k < 3; ++k) {
                if (billiards.tricks >> k & 1) {
                    draw_target_text(canvas, 632, y, names[k], white, Align::right_bottom);
                    y -= 26;
                }
            }
        }
        break;
    case PoolPhase::foul:
        draw_banner(canvas, "FOUL", 300, foul_yellow, 1);
        draw_target_text(canvas, 320, 380, "Ball in hand for the other side", white, Align::centre);
        break;
    case PoolPhase::rack_won: {
        if (billiards.game == Game::two && !billiards.together) {
            // the key ball's picture and POCKET under the table; rotation says nothing. decomp2:
            // bil_draw_hud_text state 25
            if (billiards.rule != PoolRule::rotation) {
                draw_cell(canvas, bmp_bil_nextball, 5, 3, key_ball(billiards) - 1, {.x = 212, .y = 379});
                draw_text(canvas, Font::asc2_72x64, "POCKET", {.x = 284, .y = 384, .scale_x = 0.5f, .scale_y = 0.5f,
                                                               .colour = foul_yellow});
            }
            break;
        }
        const std::string winner = billiards.together || sides_each(billiards) ? shooter_name(world, billiards.rack_winner)
                                                      : side_name(world, billiards.rack_winner);
        draw_banner(canvas, "POCKET", 200, white, 0.8f);
        draw_words_fit(canvas, winner + " wins the rack", 320, 300, Align::centre, shot_green, 1, 600);
        break;
    }
    default:
        break;
    }
}
