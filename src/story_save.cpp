#include "story_save.hpp"

#include "party.hpp"
#include "state.hpp"
#include "user_folder.hpp"
#include "world/course2.hpp"

#include <algorithm>
#include <bit>
#include <fstream>
#include <sstream>

static constexpr std::uint32_t save_every_steps = 60 * 60; // the time played, while nothing else changes
static constexpr std::int64_t most_score = 99999999;
static constexpr std::uint32_t most_steps = 0x40000000;

static std::string story_path() {
    const std::string folder = user_folder();
    return folder.empty() ? "" : folder + "story.txt";
}

// "done W BITS", "order W S S S S S S S S S S", "world W", "tally SCORE BANANAS FALLS STEPS"
static void read_story(StoryProgress& story) {
    story = {};
    const std::string path = story_path();
    if (path.empty()) {
        return;
    }
    std::ifstream file(path);
    std::string line;
    while (std::getline(file, line)) {
        std::istringstream in(line);
        std::string kind;
        in >> kind;
        if (kind == "done") {
            unsigned at = 0, bits = 0;
            if (in >> at >> bits && at < story_worlds) {
                story.done[at] = static_cast<std::uint16_t>(bits & story_world_done);
            }
        } else if (kind == "order") {
            unsigned at = 0;
            in >> at;
            for (unsigned i = 0, stage = 0; at < story_worlds && i < story_stages && in >> stage; ++i) {
                story.order[at * story_stages + i] = static_cast<std::uint8_t>(std::min(stage, 9u));
            }
        } else if (kind == "world") {
            unsigned at = 0;
            in >> at;
            story.world = static_cast<std::uint8_t>(std::min(at, 9u));
        } else if (kind == "tally") {
            std::int64_t score = 0;
            std::uint32_t bananas = 0, falls = 0, steps = 0;
            in >> score >> bananas >> falls >> steps;
            story.score = static_cast<std::int32_t>(std::clamp<std::int64_t>(score, 0, most_score));
            story.bananas = static_cast<std::uint16_t>(std::min(bananas, 0xFFFFu));
            story.falls = static_cast<std::uint16_t>(std::min(falls, 0xFFFFu));
            story.steps = std::min(steps, most_steps);
        }
    }
}

static void write_story(const StoryProgress& story) {
    const std::string path = story_path();
    if (path.empty()) {
        return;
    }
    std::ofstream file(path);
    for (int at = 0; at < story_worlds; ++at) {
        file << "done " << at << ' ' << story.done[static_cast<std::size_t>(at)] << '\n';
        file << "order " << at;
        for (int i = 0; i < story_stages; ++i) {
            file << ' ' << static_cast<int>(story.order[static_cast<std::size_t>(at * story_stages + i)]);
        }
        file << '\n';
    }
    file << "world " << static_cast<int>(story.world) << '\n';
    file << "tally " << story.score << ' ' << story.bananas << ' ' << story.falls << ' ' << story.steps << '\n';
}

static bool same_story(const StoryProgress& a, const StoryProgress& b) {
    for (int place = 0; place < story_place_count; ++place) {
        if (story_place_value(a, place) != story_place_value(b, place)) {
            return false;
        }
    }
    return true;
}

// the stages the World has cleared since last frame, added to ours in the order they were
static bool add_clears(StoryProgress& kept, const StoryProgress& last, const StoryProgress& now) {
    bool added = false;
    for (int at = 0; at < story_worlds; ++at) {
        const auto w = static_cast<std::size_t>(at);
        const int from = std::popcount(last.done[w]), to = std::popcount(now.done[w]);
        for (int i = from; i < to; ++i) {
            const int stage = now.order[w * story_stages + static_cast<std::size_t>(i)];
            if ((kept.done[w] >> stage & 1) != 0) {
                continue;
            }
            kept.order[w * story_stages + static_cast<std::size_t>(std::popcount(kept.done[w]))] =
                static_cast<std::uint8_t>(stage);
            kept.done[w] = static_cast<std::uint16_t>(kept.done[w] | 1 << stage);
            added = true;
        }
    }
    return added;
}

void keep_story(State& state) {
    StorySave& save = state.story_save;
    if (!save.loaded) {
        read_story(save.kept);
        save.loaded = true;
    }
    const World& world = state.world;
    const int seat = leading_seat(state);
    const StoryProgress now = story_progress(world, session_slot(state.session, std::max(seat, 0)));

    // at the menus: leading, the World is given ours, a place a step
    if (!in_story(world)) {
        if (save.in && save.own) {
            save.kept = now; // just left it: the world it's on and the time played
            write_story(save.kept);
        }
        save.in = save.own = false;
        save.same = seat >= 0 && same_story(now, save.kept);
        if (seat < 0 || save.same || world.screen != Screen::menu ||
            !state.commands[static_cast<std::size_t>(seat)].empty()) {
            return;
        }
        for (int place = 0; place < story_place_count; ++place) {
            const std::uint16_t value = story_place_value(save.kept, place);
            if (value != story_place_value(now, place)) {
                send_as_leader(state, {CommandKind::story, static_cast<std::uint8_t>(place), static_cast<std::int16_t>(value)});
                return;
            }
        }
        return;
    }

    // in Story: ours kept, or the party's clears added to ours
    if (!save.in) {
        save.in = true;
        save.own = save.same;
        save.last = now;
    }
    if (save.own) {
        StoryProgress timed = save.kept;
        timed.steps = now.steps;
        if (!same_story(now, timed) || now.steps >= save.kept.steps + save_every_steps) {
            save.kept = now;
            write_story(save.kept);
        }
    } else if (add_clears(save.kept, save.last, now)) {
        write_story(save.kept);
    }
    save.last = now;
}

void close_story(State& state) {
    StorySave& save = state.story_save;
    if (!save.in || !save.own) {
        return;
    }
    const int seat = leading_seat(state);
    save.kept = story_progress(state.world, session_slot(state.session, std::max(seat, 0)));
    write_story(save.kept);
}
