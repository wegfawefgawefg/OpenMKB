#include "screens/replay_banner2.hpp"

#include "screens/text.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

// decomp2: replay_banner_format_floor (American English): the course and floor, or a story run's world
static void name_floor(ReplayBanner2& banner, const ReplayShelf& shelf) {
    static const char* const courses[3] = {"BEGINNER", "ADVANCED", "EXPERT"};
    banner.name[0] = 0;
    if (banner.slot < 0 || banner.slot >= replay_slots(shelf)) {
        banner.width = 40;
        return;
    }
    const BuiltinReplay& replay = shelf.slots[static_cast<std::size_t>(banner.slot)];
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
    banner.width = 40 + 20 * static_cast<float>(std::strlen(banner.name));
}

void reset_replay_banner2(ReplayBanner2& banner, const ReplayShelf& shelf, int slot) {
    banner.active = false;
    banner.state = 1;
    banner.slot = slot;
    name_floor(banner, shelf);
    banner.x = banner.last_x = banner.to = -banner.width;
}

void show_replay_banner2(ReplayBanner2& banner, const ReplayShelf& shelf, int slot) {
    const bool first = !banner.active;
    banner.active = true;
    banner.state = 1;
    if (first) {
        banner.slot = slot;
        name_floor(banner, shelf);
    }
}

void close_replay_banner2(ReplayBanner2& banner) {
    banner.state = 4;
}

void step_replay_banner2(ReplayBanner2& banner, const ReplayShelf& shelf, int slot) {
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

void draw_replay_banner2(Canvas& canvas, const ReplayBanner2& banner, float part, float wipe) {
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
    draw_text(canvas, Font::asc2_16x16, banner.name, {.x = x, .y = 8, .colour = rgb(208, 208, 255)});
    draw_text(canvas, Font::asc2_16x16, "REPLAY", {.x = x, .y = 26});
}
