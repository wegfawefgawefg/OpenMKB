#include "world/story_seed.hpp"

#include "world/course2.hpp"

#include <algorithm>

static constexpr std::uint32_t most_story_score = 99999999;

StoryProgress story_progress(const World& world, int slot) {
    StoryProgress story;
    story.done = world.story_done;
    story.order = world.story_order;
    story.world = world.story_world;
    if (slot >= 0 && slot < max_players) {
        const auto at = static_cast<std::size_t>(slot);
        story.score = world.story_tally.score[at];
        story.bananas = world.story_tally.bananas[at];
        story.falls = world.story_tally.falls[at];
    }
    story.steps = world.story_tally.steps;
    return story;
}

std::uint16_t story_place_value(const StoryProgress& story, int place) {
    if (place >= story_place_done && place < story_place_order) {
        return story.done[static_cast<std::size_t>(place - story_place_done)];
    }
    if (place >= story_place_order && place < story_place_world) {
        const std::size_t first = static_cast<std::size_t>(place - story_place_order) * 4;
        unsigned value = 0;
        for (std::size_t i = 0; i < 4; ++i) {
            value |= static_cast<unsigned>(story.order[first + i] & 15) << (4 * i);
        }
        return static_cast<std::uint16_t>(value);
    }
    const auto score = static_cast<std::uint32_t>(story.score);
    switch (place) {
    case story_place_world:
        return story.world;
    case story_place_score_low:
        return static_cast<std::uint16_t>(score & 0xFFFF);
    case story_place_score_high:
        return static_cast<std::uint16_t>(score >> 16);
    case story_place_bananas:
        return story.bananas;
    case story_place_falls:
        return story.falls;
    case story_place_steps_low:
        return static_cast<std::uint16_t>(story.steps & 0xFFFF);
    case story_place_steps_high:
        return static_cast<std::uint16_t>(story.steps >> 16);
    default:
        return 0;
    }
}

bool in_story(const World& world) {
    if (world.run.course != Course::story) {
        return false;
    }
    return world.screen != Screen::menu || world.menu.page == MenuPage::story_stages;
}

void take_story_place(World& world, int place, int value) {
    if (world.screen != Screen::menu || in_story(world)) {
        return;
    }
    const auto bits = static_cast<std::uint16_t>(value);
    if (place >= story_place_done && place < story_place_order) {
        world.story_done[static_cast<std::size_t>(place - story_place_done)] =
            static_cast<std::uint16_t>(bits & story_world_done);
        return;
    }
    if (place >= story_place_order && place < story_place_world) {
        const std::size_t first = static_cast<std::size_t>(place - story_place_order) * 4;
        for (std::size_t i = 0; i < 4; ++i) {
            if ((bits >> (4 * i) & 15) >= story_stages) {
                return; // not a stage: none of it
            }
        }
        for (std::size_t i = 0; i < 4; ++i) {
            world.story_order[first + i] = static_cast<std::uint8_t>(bits >> (4 * i) & 15);
        }
        return;
    }
    const auto leader = static_cast<std::size_t>(world.leader);
    StoryTally& tally = world.story_tally;
    std::int32_t& score = tally.score[leader];
    const auto old = static_cast<std::uint32_t>(score);
    switch (place) {
    case story_place_world:
        if (bits < story_worlds) {
            world.story_world = static_cast<std::uint8_t>(bits);
        }
        break;
    case story_place_score_low:
    case story_place_score_high: {
        const std::uint32_t both = place == story_place_score_low ? (old & 0xFFFF0000u) | bits
                                                                  : (old & 0xFFFFu) | static_cast<std::uint32_t>(bits) << 16;
        // it becomes the balls' score as Story starts (start_story), which world_is_sound bounds
        score = static_cast<std::int32_t>(std::min(both, most_story_score));
        break;
    }
    case story_place_bananas:
        tally.bananas[leader] = bits;
        break;
    case story_place_falls:
        tally.falls[leader] = bits;
        break;
    case story_place_steps_low:
        tally.steps = (tally.steps & 0xFFFF0000u) | bits;
        break;
    case story_place_steps_high:
        tally.steps = (tally.steps & 0xFFFFu) | static_cast<std::uint32_t>(bits) << 16;
        break;
    default:
        break;
    }
}
