// Watching: a player in the party with no ball and no turn. They put themselves in it and out of it;
// out takes effect at the next stage, round or hole, so nobody drops into the middle of one. There is
// only something to watch while someone else plays: alone, nobody watches.
#include "world/invade.hpp"
#include "world/step.hpp"

// someone else plays (an invader is only here to beat the hosts)
static bool others_play(const World& world, int index) {
    for (int i = 0; i < max_players; ++i) {
        if (i != index && plays(world.players[i]) && !is_invader(world, i)) {
            return true;
        }
    }
    return false;
}

void watch_command(World& world, int index, bool watch) {
    Player& player = world.players[index];
    if (!player.here || is_invader(world, index)) {
        return;
    }
    if (watch) {
        if (!others_play(world, index)) {
            return;
        }
        player.watching = 1;
        player.play_soon = 0;
        return;
    }
    if (!player.watching) {
        return;
    }
    player.play_soon = 1;
    // in the menus, or alone on a course stage: at once
    if (world.screen == Screen::menu || (world.screen == Screen::stage && !others_play(world, index))) {
        player.watching = 0;
        player.play_soon = 0;
    }
}

// what changes when a new stage, round or hole starts
std::uint32_t round_mark(const World& world) {
    std::uint32_t mark = world.starts * 16 + static_cast<std::uint32_t>(world.screen);
    switch (world.screen) {
    case Screen::race:
        mark += static_cast<std::uint32_t>(world.race.round) << 20;
        break;
    case Screen::target:
        mark += static_cast<std::uint32_t>(world.target.round) << 20;
        break;
    case Screen::golf:
        mark += static_cast<std::uint32_t>(world.golf.hole) << 20;
        break;
    case Screen::fight:
        mark += static_cast<std::uint32_t>(world.fight.round) << 20;
        break;
    case Screen::billiards:
        mark += static_cast<std::uint32_t>(world.billiards.racks_played) << 20;
        break;
    case Screen::boat:
        mark += static_cast<std::uint32_t>(world.boat.round) << 20;
        break;
    case Screen::shot:
    case Screen::dogfight:
    case Screen::soccer:
        break;
    case Screen::baseball:
        mark += static_cast<std::uint32_t>(world.baseball.half) << 20;
        break;
    case Screen::tennis:
        mark += static_cast<std::uint32_t>(world.tennis.games_played) << 20;
        break;
    case Screen::bowling: {
        // the frame the slowest is on
        int slowest = 0xFF;
        for (const Bowler& bowler : world.bowling.bowlers) {
            slowest = bowler.in && bowler.card.frame < slowest ? bowler.card.frame : slowest;
        }
        mark += static_cast<std::uint32_t>(slowest) << 20;
        break;
    }
    default:
        break;
    }
    return mark;
}

void release_watchers(World& world, std::uint32_t mark_before) {
    // the last one playing has gone: everyone watching plays again at once
    const bool nobody_plays = !others_play(world, max_players);
    if (round_mark(world) == mark_before && !nobody_plays) {
        return;
    }
    for (Player& player : world.players) {
        if (player.play_soon || (nobody_plays && player.watching)) {
            player.watching = 0;
            player.play_soon = 0;
        }
    }
}
