// The game options' tables, and what a step along a row does.
#include "world/options.hpp"

#include "world/course.hpp"

#include <algorithm>

static constexpr int least_laps = 1, most_laps = 50;
static constexpr int train_monkeys = 6;
// Multi ball's values after Off; the last is the train
static constexpr int multi_counts[4] = {1, 3, 6, 10};

static int count_here(const World& world) {
    int count = 0;
    for (const Player& player : world.players) {
        count += player.here;
    }
    return count;
}

OptionsFor options_of_page(MenuPage page) {
    switch (page) {
    case MenuPage::target:
        return OptionsFor::target;
    case MenuPage::bowling:
        return OptionsFor::bowling;
    case MenuPage::golf:
        return OptionsFor::golf;
    case MenuPage::billiards:
        return OptionsFor::billiards;
    case MenuPage::fight:
        return OptionsFor::fight;
    case MenuPage::race:
        return OptionsFor::race;
    case MenuPage::dogfight:
        return OptionsFor::dogfight;
    case MenuPage::soccer:
        return OptionsFor::soccer;
    case MenuPage::boat:
        return OptionsFor::boat;
    case MenuPage::shot:
        return OptionsFor::shot;
    case MenuPage::baseball:
        return OptionsFor::baseball;
    case MenuPage::tennis:
        return OptionsFor::tennis;
    default:
        return OptionsFor::course;
    }
}

bool is_options_page(MenuPage page) {
    return options_of_page(page) != OptionsFor::course;
}

OptionsFor options_for(const World& world) {
    switch (world.screen) {
    case Screen::menu:
        return options_of_page(world.menu.page);
    case Screen::cutscene: // Story's
    case Screen::stage:
        return OptionsFor::course;
    case Screen::race:
        return OptionsFor::race;
    case Screen::target:
        return OptionsFor::target;
    case Screen::golf:
        return OptionsFor::golf;
    case Screen::bowling:
        return OptionsFor::bowling;
    case Screen::fight:
        return OptionsFor::fight;
    case Screen::billiards:
        return OptionsFor::billiards;
    case Screen::dogfight:
        return OptionsFor::dogfight;
    case Screen::soccer:
        return OptionsFor::soccer;
    case Screen::boat:
        return OptionsFor::boat;
    case Screen::shot:
        return OptionsFor::shot;
    case Screen::baseball:
        return OptionsFor::baseball;
    case Screen::tennis:
        return OptionsFor::tennis;
    }
    return OptionsFor::course;
}

OptionRows game_options(const World& world, OptionsFor table) {
    OptionRows list = {};
    const auto add = [&](Option option, bool applies = true) {
        if (applies && list.count < most_options) {
            list.rows[static_cast<std::size_t>(list.count++)] = option;
        }
    };
    // alone, nothing bumps and nobody waits a turn
    const bool others = count_here(world) > 1;
    const RaceMode race = world.race_rules.mode;
    switch (table) {
    case OptionsFor::course:
        add(Option::course_mode);
        add(Option::multi_ball);
        add(Option::glove);
        add(Option::bumping, others);
        // Rush brings everyone back at once
        add(Option::fall_out, others && (world.rush.next != CourseMode::rush || world.rush.mode != CourseMode::rush));
        break;
    case OptionsFor::target:
        add(Option::target_rounds);
        add(Option::turns, others);
        break;
    case OptionsFor::bowling:
        add(Option::bowling_kind);
        add(Option::bowling_rule, world.game == Game::two && world.bowling_challenge == 0);
        add(Option::bowling_special, world.game == Game::two && world.bowling_challenge == 0 && world.bowling_rule == 0);
        add(Option::turns, others);
        break;
    case OptionsFor::golf:
        add(Option::golf_holes);
        add(Option::golf_match, world.game == Game::two && others);
        add(Option::turns, others);
        add(Option::bumping, others);
        break;
    case OptionsFor::billiards:
        add(Option::billiards_rule, world.game == Game::two);
        add(Option::billiards_racks);
        add(Option::billiards_level, !others); // the computer plays the one alone
        add(Option::billiards_way, others);
        break;
    case OptionsFor::fight:
        add(Option::fight_wins);
        add(Option::fight_time, world.game != Game::two); // game 2: always a minute
        add(Option::fight_stage);
        add(Option::fight_fill);
        break;
    case OptionsFor::race:
        // a grand prix runs every track with their own laps; a time attack has no other racers, no
        // handicap and no items
        add(Option::race_mode);
        add(Option::race_track, race != RaceMode::grand_prix);
        add(Option::race_laps, race == RaceMode::one_track);
        add(Option::race_computers, race != RaceMode::time_attack);
        add(Option::race_handicap, race != RaceMode::time_attack);
        add(Option::race_items, race != RaceMode::time_attack);
        add(Option::fall_out, others);
        break;
    case OptionsFor::dogfight:
        add(Option::dogfight_mode);
        add(Option::dogfight_minutes, world.dogfight_rules.survival == 0);
        add(Option::dogfight_stage);
        add(Option::dogfight_fill);
        break;
    case OptionsFor::soccer:
        // a penalty shoot-out has no clock; a tournament is everyone against the computer's four teams
        add(Option::soccer_mode);
        add(Option::soccer_time, world.soccer_rules.mode != static_cast<int>(SoccerMode::penalties));
        add(Option::soccer_penalties, world.soccer_rules.mode != static_cast<int>(SoccerMode::penalties));
        add(Option::soccer_level);
        add(Option::soccer_team_a);
        add(Option::soccer_team_b, world.soccer_rules.mode != static_cast<int>(SoccerMode::tournament));
        add(Option::soccer_teams, others && world.soccer_rules.mode != static_cast<int>(SoccerMode::tournament));
        break;
    case OptionsFor::boat:
        // a grand prix rows every course
        add(Option::boat_mode);
        add(Option::boat_course, world.boat_rules.mode == BoatMode::one_course);
        // decomp2: fn_3_12644: the laps are the course's; Water Dragon Route has one
        add(Option::boat_laps, world.boat_rules.mode == BoatMode::one_course && world.boat_rules.course != 2);
        add(Option::boat_computers);
        add(Option::boat_items);
        add(Option::boat_catch_up, others);
        break;
    case OptionsFor::shot:
        add(Option::shot_course);
        add(Option::shot_reload);
        add(Option::shot_items);
        break;
    case OptionsFor::baseball:
        add(Option::baseball_innings);
        add(Option::baseball_mercy);
        add(Option::baseball_level);
        break;
    case OptionsFor::tennis:
        add(Option::tennis_players, count_here(world) <= 3);
        add(Option::tennis_court);
        add(Option::tennis_games);
        add(Option::tennis_sets);
        add(Option::tennis_tie_break);
        add(Option::tennis_level);
        break;
    }
    return list;
}

Option page_option(const World& world, int item) {
    const OptionRows list = game_options(world, options_of_page(world.menu.page));
    const int at = std::clamp(item - 1, 0, std::max(list.count - 1, 0));
    return list.rows[static_cast<std::size_t>(at)];
}

int option_values(Option option) {
    switch (option) {
    case Option::course_mode:
        return course_modes;
    case Option::multi_ball:
        return 5;
    case Option::glove:
        return 3;
    case Option::bot_invaders:
        return bot_invader_settings;
    case Option::target_rounds:
    case Option::golf_holes:
    case Option::race_mode:
        return 3;
    case Option::golf_match:
        return 2;
    case Option::bowling_special:
        return 4;
    case Option::bowling_rule:
        return 3;
    case Option::billiards_racks:
        return 50;
    case Option::billiards_rule:
        return static_cast<int>(PoolRule::count);
    case Option::billiards_level:
    case Option::fight_wins:
        return 5;
    case Option::fight_time:
    case Option::fight_fill:
    case Option::dogfight_fill:
        return 4;
    case Option::dogfight_minutes:
    case Option::dogfight_stage:
    case Option::soccer_mode:
        return 3;
    case Option::soccer_time:
        return soccer_times;
    case Option::soccer_level:
        return soccer_levels;
    case Option::soccer_team_a:
    case Option::soccer_team_b:
        return 4;
    case Option::fight_stage:
        return 1 + fight_stages;
    case Option::race_track:
        return race_tracks;
    case Option::race_laps:
        return most_laps;
    case Option::boat_course:
        return boat_courses;
    case Option::shot_course:
        return shot_courses;
    case Option::boat_laps:
        return max_boat_laps;
    case Option::baseball_innings:
        return 9;
    case Option::baseball_level:
    case Option::tennis_games:
    case Option::tennis_level:
        return 5;
    case Option::tennis_court:
    case Option::tennis_sets:
        return 3;
    default:
        return 2;
    }
}

int option_value(const World& world, Option option) {
    const RaceRules& race = world.race_rules;
    switch (option) {
    case Option::course_mode:
        return static_cast<int>(world.rush.next);
    case Option::multi_ball: {
        if (world.chained && world.multi_balls > 1) {
            return 4;
        }
        int at = 0;
        while (at < 3 && multi_counts[at] < world.multi_balls) {
            at += 1;
        }
        return at;
    }
    case Option::glove:
        return world.glove_toy;
    case Option::bumping:
        return world.bumping;
    case Option::fall_out:
        return static_cast<int>(world.party_fall_out);
    case Option::invasions:
        return world.allow_invasions;
    case Option::bot_invaders:
        return world.bot_invaders % bot_invader_settings;
    case Option::turns:
        return world.turns;
    case Option::target_rounds:
        return world.game == Game::two ? (world.target_length + 1) % 3 : world.target_length; // game 2's 3, 6, 9
    case Option::bowling_kind:
        return world.bowling_challenge;
    case Option::bowling_special:
        return world.bowling_special;
    case Option::bowling_rule:
        return world.bowling_rule;
    case Option::golf_holes:
        return world.golf_course;
    case Option::golf_match:
        return world.golf_match;
    case Option::billiards_racks:
        return world.billiards_rules.racks;
    case Option::billiards_rule:
        return static_cast<int>(world.billiards_rules.rule);
    case Option::billiards_level:
        return world.billiards_rules.level;
    case Option::billiards_way:
        return world.billiards_rules.together;
    case Option::fight_wins:
        return world.fight_rules.wins - 1;
    case Option::fight_time:
        return world.fight_rules.time;
    case Option::fight_stage:
        return world.fight_rules.stage;
    case Option::fight_fill:
        return world.fight_rules.fill;
    case Option::race_mode:
        return static_cast<int>(race.mode);
    case Option::race_track:
        return race.track;
    case Option::race_laps:
        return race.laps[race.track % race_tracks] - least_laps;
    case Option::race_computers:
        return race.computers;
    case Option::race_handicap:
        return race.handicap;
    case Option::race_items:
        return race.items;
    case Option::dogfight_minutes:
        return world.dogfight_rules.minutes;
    case Option::dogfight_mode:
        return world.dogfight_rules.survival;
    case Option::dogfight_stage:
        return world.dogfight_rules.stage;
    case Option::dogfight_fill:
        return world.dogfight_rules.fill;
    case Option::soccer_mode:
        return world.soccer_rules.mode;
    case Option::soccer_time:
        return world.soccer_rules.time;
    case Option::soccer_penalties:
        return world.soccer_rules.penalties;
    case Option::soccer_level:
        return world.soccer_rules.level;
    case Option::soccer_team_a:
        return world.soccer_rules.chara[0];
    case Option::soccer_team_b:
        return world.soccer_rules.chara[1];
    case Option::soccer_teams:
        return world.soccer_rules.teams;
    case Option::boat_mode:
        return static_cast<int>(world.boat_rules.mode);
    case Option::boat_course:
        return world.boat_rules.course;
    case Option::boat_laps:
        return world.boat_rules.laps[world.boat_rules.course % boat_courses] - 1;
    case Option::boat_computers:
        return world.boat_rules.computers;
    case Option::boat_items:
        return world.boat_rules.items;
    case Option::boat_catch_up:
        return world.boat_rules.catch_up;
    case Option::shot_course:
        return world.shot_rules.course;
    case Option::shot_reload:
        return world.shot_rules.auto_reload;
    case Option::shot_items:
        return world.shot_rules.items;
    // stored so that all zeros are the original's defaults
    case Option::baseball_innings:
        return 8 - world.baseball_rules.innings % 9; // 1 to 9 innings
    case Option::baseball_level:
        return (world.baseball_rules.level + 2) % 5;
    case Option::baseball_mercy:
        return world.baseball_rules.mercy == 0;
    case Option::tennis_players:
        return world.tennis_rules.doubles;
    case Option::tennis_court:
        return world.tennis_rules.court % 3;
    case Option::tennis_games:
        return (world.tennis_rules.games + 2) % 5; // 2 to 6 games
    case Option::tennis_sets:
        return (world.tennis_rules.sets + 1) % 3; // best of 1, 3, 5
    case Option::tennis_tie_break:
        return world.tennis_rules.tie_break;
    case Option::tennis_level:
        return (world.tennis_rules.level + 2) % 5;
    case Option::count:
        break;
    }
    return 0;
}

static void set_option(World& world, Option option, int value) {
    const auto byte = static_cast<std::uint8_t>(value);
    RaceRules& race = world.race_rules;
    switch (option) {
    case Option::course_mode:
        world.rush.next = static_cast<CourseMode>(value);
        break;
    case Option::multi_ball:
        world.chained = value == 4;
        world.multi_balls = static_cast<std::uint8_t>(value == 4 ? train_monkeys : multi_counts[value]);
        break;
    case Option::glove:
        world.glove_toy = byte;
        break;
    case Option::bumping:
        world.bumping = byte;
        break;
    case Option::fall_out:
        world.party_fall_out = static_cast<FallOut>(value);
        break;
    case Option::invasions:
        world.allow_invasions = byte;
        break;
    case Option::bot_invaders:
        world.bot_invaders = byte;
        break;
    case Option::turns:
        world.turns = byte;
        break;
    case Option::target_rounds:
        world.target_length = world.game == Game::two ? static_cast<std::uint8_t>((byte + 2) % 3) : byte;
        break;
    case Option::bowling_kind:
        world.bowling_challenge = byte;
        break;
    case Option::bowling_special:
        world.bowling_special = byte;
        break;
    case Option::bowling_rule:
        world.bowling_rule = byte;
        break;
    case Option::golf_holes:
        world.golf_course = byte;
        break;
    case Option::golf_match:
        world.golf_match = byte;
        break;
    case Option::billiards_racks:
        world.billiards_rules.racks = byte;
        break;
    case Option::billiards_rule:
        world.billiards_rules.rule = static_cast<PoolRule>(byte);
        break;
    case Option::billiards_level:
        world.billiards_rules.level = byte;
        break;
    case Option::billiards_way:
        world.billiards_rules.together = byte;
        break;
    case Option::fight_wins:
        world.fight_rules.wins = static_cast<std::uint8_t>(value + 1);
        break;
    case Option::fight_time:
        world.fight_rules.time = byte;
        break;
    case Option::fight_stage:
        world.fight_rules.stage = byte;
        break;
    case Option::fight_fill:
        world.fight_rules.fill = byte;
        break;
    case Option::race_mode:
        race.mode = static_cast<RaceMode>(value);
        break;
    case Option::race_track:
        race.track = byte;
        break;
    case Option::race_laps:
        race.laps[race.track % race_tracks] = static_cast<std::uint8_t>(value + least_laps);
        break;
    case Option::race_computers:
        race.computers = byte;
        break;
    case Option::race_handicap:
        race.handicap = byte;
        break;
    case Option::race_items:
        race.items = byte;
        break;
    case Option::dogfight_minutes: {
        // mid-match the clock moves by as much
        const int before = dogfight_minutes(world.dogfight_rules);
        world.dogfight_rules.minutes = byte;
        Dogfight& fight = world.dogfight;
        if (world.screen == Screen::dogfight && fight.phase <= DogfightPhase::play && fight.clock_start > 0) {
            const int more = (dogfight_minutes(world.dogfight_rules) - before) * 3600;
            fight.clock_start += more;
            fight.clock = std::max(fight.clock + more, 60);
        }
        break;
    }
    case Option::dogfight_mode: // from the next match
        world.dogfight_rules.survival = byte;
        break;
    case Option::dogfight_stage:
        world.dogfight_rules.stage = byte;
        break;
    case Option::dogfight_fill:
        world.dogfight_rules.fill = byte;
        break;
    case Option::soccer_mode: // from the next match
        world.soccer_rules.mode = byte;
        break;
    case Option::soccer_time: { // mid-half the clock moves by as much
        const int before = soccer_half_seconds(world.soccer_rules);
        world.soccer_rules.time = byte;
        if (world.screen == Screen::soccer && world.soccer.state.state <= SoccerStage::game) {
            const int more = 60 * (soccer_half_seconds(world.soccer_rules) - before);
            world.soccer.match.time = std::max(world.soccer.match.time + more, 60);
            world.soccer.match.time_limit = std::max(world.soccer.match.time_limit + more, 60);
        }
        break;
    }
    case Option::soccer_penalties:
        world.soccer_rules.penalties = byte;
        world.soccer.state.penalties = static_cast<std::int8_t>(byte);
        break;
    case Option::soccer_level: // the tournament's later rounds stay that much quicker
        world.soccer_rules.level = byte;
        if (world.screen == Screen::soccer) {
            SoccerState& state = world.soccer.state;
            const int quicker = state.think_left - state.think_time;
            state.think_left = static_cast<std::int8_t>(soccer_think_time(world.soccer_rules));
            state.think_time = static_cast<std::int8_t>(std::max(state.think_left - quicker, 1));
        }
        break;
    case Option::soccer_team_a:
    case Option::soccer_team_b:
        world.soccer_rules.chara[option == Option::soccer_team_b] = byte;
        if (world.screen == Screen::soccer) {
            const std::array<std::int8_t, 2> chara = world.soccer.match.chara, formation = world.soccer.match.formation;
            soccer_charas(world.soccer, world.soccer_rules);
            if (world.soccer.state.mode == 1) { // the tournament's rival stays
                world.soccer.match.chara[1] = chara[1];
                world.soccer.match.formation[1] = formation[1];
            }
        }
        break;
    case Option::soccer_teams: // from the next match
        world.soccer_rules.teams = byte;
        break;
    case Option::boat_mode:
        world.boat_rules.mode = static_cast<BoatMode>(value);
        break;
    case Option::boat_course:
        world.boat_rules.course = byte;
        break;
    case Option::boat_laps:
        world.boat_rules.laps[world.boat_rules.course % boat_courses] = static_cast<std::uint8_t>(value + 1);
        break;
    case Option::boat_computers:
        world.boat_rules.computers = byte;
        break;
    case Option::boat_items:
        world.boat_rules.items = byte;
        break;
    case Option::boat_catch_up:
        world.boat_rules.catch_up = byte;
        break;
    case Option::shot_course:
        world.shot_rules.course = byte;
        break;
    case Option::shot_reload:
        world.shot_rules.auto_reload = byte;
        break;
    case Option::shot_items:
        world.shot_rules.items = byte;
        break;
    case Option::baseball_innings:
        world.baseball_rules.innings = static_cast<std::uint8_t>(8 - value);
        break;
    case Option::baseball_level:
        world.baseball_rules.level = static_cast<std::uint8_t>((value + 3) % 5);
        break;
    case Option::baseball_mercy:
        world.baseball_rules.mercy = value == 0;
        break;
    case Option::tennis_players:
        world.tennis_rules.doubles = byte;
        break;
    case Option::tennis_court:
        world.tennis_rules.court = byte;
        break;
    case Option::tennis_games:
        world.tennis_rules.games = static_cast<std::uint8_t>((value + 3) % 5);
        break;
    case Option::tennis_sets:
        world.tennis_rules.sets = static_cast<std::uint8_t>((value + 2) % 3);
        break;
    case Option::tennis_tie_break:
        world.tennis_rules.tie_break = byte;
        break;
    case Option::tennis_level:
        world.tennis_rules.level = static_cast<std::uint8_t>((value + 3) % 5);
        break;
    case Option::count:
        break;
    }
}

// on a course stage, new monkeys start the stage again at once, as a retry
static void restart_course_stage(World& world) {
    if (world.screen != Screen::stage || world.started_stage == 0) {
        return;
    }
    world.started_stage = 0;
    world.run.tries = static_cast<std::uint8_t>(std::min(world.run.tries + 1, 255));
}

void change_option(World& world, Option option, int by) {
    if (option >= Option::count) {
        return;
    }
    const int count = option_values(option);
    const int now = option_value(world, option);
    by = by < 0 ? -1 : 1;
    // laps stop at their ends; the rest go round
    if (option == Option::race_laps || option == Option::boat_laps) {
        set_option(world, option, std::clamp(now + by, 0, count - 1));
        return;
    }
    set_option(world, option, (now + by + count) % count);
    if (option == Option::multi_ball) {
        restart_course_stage(world);
    }
    // the stage in play is played the new way from its start; once it is decided, the next one is
    if (option == Option::course_mode && world.end == StageEnd::none && world.rush.over_steps == 0 &&
        !is_bonus_stage(world)) {
        restart_course_stage(world);
    }
}
