#include "screens/replay_banner.hpp"

#include "screens/text.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

// decomp: replay_banner_format_floor: FLOOR, EXTRA or MASTER and the floor (decomp2's, American English: the
// course and floor, or a story run's world)
static void name_floor(ReplayBanner& banner, const ReplayShelf& shelf) {
    static const char* const courses[3] = {"BEGINNER", "ADVANCED", "EXPERT"};
    banner.name[0] = 0;
    banner.player[0] = 0;
    banner.game = shelf.game;
    if (banner.slot < 0 || banner.slot >= replay_slots(shelf)) {
        banner.width = 40;
        return;
    }
    const BuiltinReplay& replay = shelf.slots[static_cast<std::size_t>(banner.slot)];
    banner.difficulty = std::clamp(replay.difficulty, 0, 2);
    banner.flags = replay.flags;
    if (shelf.game == Game::one) {
        const char* what = (replay.flags & 0x40) ? "MASTER" : (replay.flags & 0x20) ? "EXTRA" : "FLOOR";
        std::snprintf(banner.name, sizeof banner.name, "%s %d", what, replay.floor);
        std::snprintf(banner.player, sizeof banner.player, "%.4s", replay.player);
    } else {
        const char* course = courses[std::clamp(replay.world, 0, 2)];
        if (replay.flags & 0x1000) {
            std::snprintf(banner.name, sizeof banner.name, "WORLD %d-%d", replay.world + 1, replay.floor + 1);
        } else if (replay.flags & 0x800) {
            std::snprintf(banner.name, sizeof banner.name, "MASTER EX. %d", replay.floor);
        } else if (replay.flags & 0x40) {
            std::snprintf(banner.name, sizeof banner.name, "MASTER %d", replay.floor);
        } else if (replay.flags & 0x20) {
            std::snprintf(banner.name, sizeof banner.name, "%s EX. %d", course, replay.floor);
        } else {
            std::snprintf(banner.name, sizeof banner.name, "%s %d", course, replay.floor);
        }
    }
    banner.width = 40 + 20 * static_cast<float>(std::strlen(banner.name));
}

void reset_replay_banner(ReplayBanner& banner, const ReplayShelf& shelf, int slot) {
    banner.active = false;
    banner.state = 1;
    banner.slot = slot;
    name_floor(banner, shelf);
    banner.x = banner.last_x = banner.to = -banner.width;
}

void show_replay_banner(ReplayBanner& banner, const ReplayShelf& shelf, int slot) {
    const bool first = !banner.active;
    banner.active = true;
    banner.state = 1;
    if (first) {
        banner.slot = slot;
        name_floor(banner, shelf);
    }
}

void close_replay_banner(ReplayBanner& banner) {
    banner.state = 4;
}

void step_replay_banner(ReplayBanner& banner, const ReplayShelf& shelf, int slot) {
    banner.last_x = banner.x;
    if (!banner.active) {
        return;
    }
    switch (banner.state) {
    case 1:
        banner.state = 2;
        banner.to = 8;
        break;
    case 2:
        if (banner.slot != slot) {
            banner.state = 3;
            banner.to = -banner.width;
        }
        break;
    case 3:
        if (banner.x == banner.to) {
            banner.state = 1;
            banner.slot = slot;
            name_floor(banner, shelf);
        }
        break;
    case 4:
        banner.state = 0;
        banner.to = -banner.width;
        break;
    default:
        break;
    }
    constexpr float speed = 10.666667f;
    if (banner.x > banner.to) {
        banner.x = std::max(banner.x - speed, banner.to);
    } else if (banner.x < banner.to) {
        banner.x = std::min(banner.x + speed, banner.to);
    }
}

// decomp: draw_replay_banner: the course's square (not on Master), the floor in the HUD's capitals (Extra's
// yellow), and under it the player's name in orange, 'S and REPLAY
static void draw_banner1(Canvas& canvas, const ReplayBanner& banner, float x) {
    float text_x = 4 + x;
    if (!(banner.flags & 0x40)) {
        const char mark[2] = {static_cast<char>('4' + banner.difficulty), 0};
        draw_text(canvas, Font::course_squares, mark, {.x = x, .y = 12, .scale_x = 0.5f, .scale_y = 0.5f});
        text_x = 40 + x;
    }
    const bool extra = (banner.flags & 0x20) != 0;
    draw_text(canvas, Font::asc_20x20, banner.name,
              {.x = text_x, .y = 8, .colour = extra ? rgb(255, 255, 0) : rgb(255, 255, 255),
               .add = extra ? rgb(64, 64, 64, 0) : rgb(0, 0, 0, 0)});
    float line_x = 40 + x;
    if (banner.player[0] != 0) {
        draw_text(canvas, Font::asc_8x16, banner.player,
                  {.x = line_x, .y = 28, .colour = rgb(255, 128, 0), .add = rgb(64, 48, 48, 0)});
        line_x += text_width(Font::asc_8x16, banner.player);
        draw_text(canvas, Font::asc_8x16, "'S ", {.x = line_x, .y = 28});
        line_x += text_width(Font::asc_8x16, "'S ");
    }
    draw_text(canvas, Font::asc_8x16, "REPLAY", {.x = line_x, .y = 28});
}

void draw_replay_banner(Canvas& canvas, const ReplayBanner& banner, float part, float wipe) {
    if (!banner.active || banner.name[0] == 0) {
        return;
    }
    float x = banner.last_x + (banner.x - banner.last_x) * part;
    if (x + banner.width > 640 - wipe) {
        x = 640 - wipe - banner.width;
    }
    if (x + banner.width <= 0) {
        return;
    }
    if (banner.game == Game::one) {
        draw_banner1(canvas, banner, x);
        return;
    }
    draw_text(canvas, Font::asc2_16x16, banner.name, {.x = x, .y = 8, .colour = rgb(208, 208, 255)});
    draw_text(canvas, Font::asc2_16x16, "REPLAY", {.x = x, .y = 26});
}
