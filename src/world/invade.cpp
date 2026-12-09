// The invader's part of a game: arriving, what decides it, the cards and leaving. The rest of the
// world plays them as an ordinary player.
#include "world/invade.hpp"

#include "world/course.hpp"
#include "world/step.hpp"

bool is_invader(const World& world, int player) {
    return world.invasion.phase != InvasionPhase::none && world.invasion.player == player;
}

// over, keeping what the next stage needs to know
static void clear_invasion(Invasion& invasion) {
    const std::uint8_t new_course = invasion.new_course;
    invasion = {};
    invasion.new_course = new_course;
}

void send_bot_home(World& world) {
    if (world.invasion.phase == InvasionPhase::none || !world.invasion.bot) {
        return;
    }
    leave_world(world, world.invasion.player);
    clear_invasion(world.invasion);
}

static void arrive(World& world, int player, int monkey, int colour) {
    Player& joiner = world.players[player];
    joiner = {};
    joiner.here = 1;
    joiner.monkey = static_cast<std::uint8_t>(monkey % 4);
    joiner.ball_colour = static_cast<std::uint8_t>(colour % 10);
    clear_invasion(world.invasion);
    world.invasion.player = static_cast<std::uint8_t>(player);
    world.invasion.phase = InvasionPhase::arriving;
    add_cue(world, CueKind::invasion, player, invasion_arrive, {});
}

static bool host_in_goal(const World& world) {
    for (const Ball& ball : world.balls) {
        if (ball.used && ball.state == BallState::goal && !is_invader(world, ball.player)) {
            return true;
        }
    }
    return false;
}

// the world's own invader, in the last free place
static void send_bot(World& world) {
    int player = max_players - 1;
    while (player >= 0 && world.players[player].here) {
        player -= 1;
    }
    if (player < 0) {
        return;
    }
    const int monkey = static_cast<int>(random_part(world) * 4) % 4;
    const int colour = static_cast<int>(random_part(world) * 10) % 10;
    const int name = static_cast<int>(random_part(world) * phantom_names) % phantom_names;
    arrive(world, player, monkey, colour);
    world.invasion.bot = 1;
    world.invasion.bot_name = static_cast<std::uint8_t>(name);
}

// one stage in so many, by the setting: Off, Rarely, Sometimes, Often
static constexpr int bot_odds[bot_invader_settings] = {0, 50, 20, 6};
static constexpr int bot_soonest = 240; // steps of play before one may come
static constexpr int bot_spread = 600;

void plan_bot_invader(World& world) {
    Invasion& invasion = world.invasion;
    const bool first = invasion.new_course != 0;
    invasion.new_course = 0;
    invasion.bot_wait = 0;
    const int setting = world.bot_invaders;
    if (setting == 0) {
        return;
    }
    if (setting == bot_invaders_always) {
        invasion.bot_wait = 30;
        return;
    }
    if (world.run.course == Course::none || first || is_bonus_stage(world) || setting >= bot_invader_settings) {
        return;
    }
    if (random_part(world) * static_cast<float>(bot_odds[setting]) >= 1) {
        return;
    }
    invasion.bot_wait = static_cast<std::uint16_t>(bot_soonest + random_part(world) * bot_spread);
}

void invade_world(World& world, int player, int monkey, int colour) {
    // a real invader takes a bot's place
    send_bot_home(world);
    Player& joiner = world.players[player];
    if (joiner.here || !world.allow_invasions || world.screen == Screen::menu ||
        world.invasion.phase != InvasionPhase::none) {
        return;
    }
    arrive(world, player, monkey, colour);
}

bool invader_bumps(const World& world, int player_a, int player_b) {
    return world.invasion.phase == InvasionPhase::arriving || world.invasion.phase == InvasionPhase::on
               ? is_invader(world, player_a) || is_invader(world, player_b)
               : false;
}

// the best of the others and the invader, in a party game that has come to its results; none
// before then
static InvasionEnd party_game_end(const World& world) {
    std::array<int, max_players> order{};
    int count = 0;
    switch (world.screen) {
    case Screen::race:
        if (world.race.phase != RacePhase::result) {
            return InvasionEnd::none;
        }
        order[0] = world.race.by_place[0];
        count = 1;
        break;
    case Screen::fight:
        if (world.fight.phase != FightPhase::results) {
            return InvasionEnd::none;
        }
        count = fight_standings(world, order);
        break;
    case Screen::dogfight:
        if (world.dogfight.phase != DogfightPhase::results) {
            return InvasionEnd::none;
        }
        count = dogfight_standings(world, order);
        break;
    case Screen::target:
        if (world.target.phase != TargetPhase::results) {
            return InvasionEnd::none;
        }
        count = target_standings(world, order);
        break;
    case Screen::golf:
        if (world.golf.phase != GolfPhase::results) {
            return InvasionEnd::none;
        }
        count = golf_standings(world, order);
        break;
    case Screen::bowling:
        if (world.bowling.phase != BowlingPhase::results) {
            return InvasionEnd::none;
        }
        count = bowling_standings(world, order);
        break;
    case Screen::boat:
        if (world.boat.phase != BoatPhase::result) {
            return InvasionEnd::none;
        }
        order[0] = world.boat.by_place[0];
        count = 1;
        break;
    case Screen::shot:
        if (world.shot.phase != ShotPhase::result && world.shot.phase != ShotPhase::result2) {
            return InvasionEnd::none;
        }
        count = shot_standings(world, order);
        break;
    case Screen::menu:
    case Screen::cutscene:
    case Screen::stage:
    case Screen::billiards:
    case Screen::soccer:
        return InvasionEnd::none; // billiards, soccer: not read yet
    case Screen::baseball:
    case Screen::tennis:
        return InvasionEnd::none; // billiards, baseball, tennis: not read yet
    }
    return count > 0 && is_invader(world, order[0]) ? InvasionEnd::invader_won : InvasionEnd::hosts_won;
}

// on a course: a host off the stage, the invader off it, or the stage over
static InvasionEnd stage_end(const World& world) {
    bool host_in_goal = false;
    for (const Ball& ball : world.balls) {
        if (!ball.used || !world.players[ball.player].here) {
            continue;
        }
        const bool invader = is_invader(world, ball.player);
        if (ball.fell_out && ball.state == BallState::play) {
            return invader ? InvasionEnd::hosts_won : InvasionEnd::invader_won;
        }
        host_in_goal = host_in_goal || (!invader && ball.state == BallState::goal);
    }
    if (host_in_goal || world.end != StageEnd::none) {
        return InvasionEnd::hosts_won;
    }
    return InvasionEnd::none;
}

static void set_phase(Invasion& invasion, InvasionPhase phase) {
    invasion.phase = phase;
    invasion.steps = 0;
}

void step_invasion(World& world) {
    Invasion& invasion = world.invasion;
    if (invasion.phase == InvasionPhase::none) {
        // a bot on its way, while the stage is being played
        if (invasion.bot_wait > 0 && world.screen != Screen::stage) {
            invasion.bot_wait = 0;
        }
        if (invasion.bot_wait > 0 && world.phase == StagePhase::play && world.end == StageEnd::none &&
            !host_in_goal(world) && --invasion.bot_wait == 0) {
            send_bot(world);
        }
        return;
    }
    const int invader = invasion.player;
    // gone of their own accord, or the party went back to the menus
    if (!world.players[invader].here ||
        (world.screen == Screen::menu && invasion.phase != InvasionPhase::leaving)) {
        if (world.players[invader].here) {
            leave_world(world, invader);
        }
        clear_invasion(invasion);
        return;
    }
    if (invasion.steps < 0xFFFF) {
        invasion.steps += 1;
    }
    switch (invasion.phase) {
    case InvasionPhase::none:
        break;
    case InvasionPhase::arriving:
        if (invasion.steps == invasion_arrive_steps / 2) {
            add_cue(world, CueKind::invasion, invader, invasion_banner, {});
        }
        if (invasion.steps >= invasion_arrive_steps) {
            set_phase(invasion, InvasionPhase::on);
        }
        break;
    case InvasionPhase::on: {
        const InvasionEnd end = world.screen == Screen::stage ? stage_end(world) : party_game_end(world);
        if (end != InvasionEnd::none) {
            invasion.end = end;
            set_phase(invasion, InvasionPhase::over);
            add_cue(world, CueKind::invasion, invader,
                    end == InvasionEnd::invader_won ? invasion_invader_won : invasion_hosts_won, {});
        }
        break;
    }
    case InvasionPhase::over:
        if (invasion.steps >= invasion_over_steps) {
            set_phase(invasion, InvasionPhase::leaving);
            add_cue(world, CueKind::invasion, invader, invasion_leave, {});
        }
        break;
    case InvasionPhase::leaving:
        if (invasion.steps >= invasion_leave_steps) {
            leave_world(world, invader);
            clear_invasion(invasion);
        }
        break;
    }
}
