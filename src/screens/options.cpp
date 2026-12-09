// The game options as words and pictures.
#include "screens/options.hpp"

#include "screens/race_menu.hpp"
#include "screens/ui.hpp"

const char* option_label(Option option) {
    switch (option) {
    case Option::course_mode:
    case Option::race_mode:
    case Option::boat_mode:
        return "Mode";
    case Option::multi_ball:
        return "Multi ball";
    case Option::glove:
        return "Glove";
    case Option::bumping:
        return "Balls bump";
    case Option::fall_out:
        return "Fall out";
    case Option::invasions:
        return "Invasions";
    case Option::bot_invaders:
        return "Bot invaders";
    case Option::turns:
    case Option::billiards_way:
        return "Turns";
    case Option::target_rounds:
        return "Rounds";
    case Option::bowling_kind:
        return "Game";
    case Option::golf_holes:
        return "Holes";
    case Option::golf_match:
        return "Play";
    case Option::bowling_special:
        return "Special";
    case Option::bowling_rule:
        return "Play";
    case Option::billiards_racks:
        return "Racks";
    case Option::billiards_rule:
        return "Rule";
    case Option::billiards_level:
    case Option::fight_fill:
    case Option::race_computers:
    case Option::dogfight_fill:
    case Option::boat_computers:
        return "Computers";
    case Option::dogfight_minutes:
        return "Time";
    case Option::dogfight_mode:
        return "Mode";
    case Option::soccer_mode:
        return "Mode";
    case Option::soccer_time:
        return "Time";
    case Option::soccer_penalties:
        return "Penalties";
    case Option::soccer_level:
        return "Computer";
    case Option::soccer_team_a:
        return "Team 1";
    case Option::soccer_team_b:
        return "Team 2";
    case Option::soccer_teams:
        return "Teams";
    case Option::dogfight_stage:
        return "Stage";
    case Option::fight_wins:
        return "Wins";
    case Option::fight_time:
        return "Round time";
    case Option::fight_stage:
        return "Stage";
    case Option::race_track:
        return "Track";
    case Option::race_laps:
    case Option::boat_laps:
        return "Laps";
    case Option::race_handicap:
    case Option::boat_catch_up:
        return "Handicap";
    case Option::baseball_innings:
        return "Innings";
    case Option::baseball_mercy:
        return "Mercy rule";
    case Option::baseball_level:
    case Option::tennis_level:
        return "Computer";
    case Option::tennis_players:
        return "Players";
    case Option::tennis_court:
        return "Court";
    case Option::tennis_games:
        return "Games a set";
    case Option::tennis_sets:
        return "Sets";
    case Option::tennis_tie_break:
        return "Tie-break";
    case Option::race_items:
    case Option::boat_items:
    case Option::shot_items:
        return "Items";
    case Option::boat_course:
    case Option::shot_course:
        return "Course";
    case Option::shot_reload:
        return "Auto reload";
    case Option::count:
        break;
    }
    return "";
}

std::string option_text(const World& world, Option option) {
    const int value = option_value(world, option);
    const auto pick = [value](std::initializer_list<const char*> names) {
        const int at = value < 0 || value >= static_cast<int>(names.size()) ? 0 : value;
        return std::string(names.begin()[at]);
    };
    switch (option) {
    case Option::course_mode:
        return pick({"Original", "Rush", "Race"});
    case Option::fall_out:
        return pick({"Original", "Fast"});
    case Option::multi_ball:
        return pick({"Off", "3", "6", "10", "Train"});
    case Option::glove:
        return pick({"Off", "Everyone", "Each picks"});
    case Option::bot_invaders:
        return pick({"Off", "Rarely", "Sometimes", "Often"});
    case Option::bumping:
    case Option::invasions:
    case Option::race_computers:
    case Option::race_handicap:
    case Option::race_items:
    case Option::boat_computers:
    case Option::boat_items:
    case Option::boat_catch_up:
    case Option::shot_reload:
    case Option::shot_items:
        return pick({"Off", "On"});
    case Option::shot_course:
        return pick({"Jungle Wars", "Ocean Attack", "Planet Monkeys"});
    case Option::turns:
        return pick({"All at once", "Taking turns"});
    case Option::target_rounds:
        return world.game == Game::two ? pick({"3", "6", "9"}) : pick({"5", "10", "15"});
    case Option::bowling_kind:
        return pick({"Ten frames", "Challenge"});
    case Option::golf_holes:
        return pick({"18 holes", "Front 9", "Back 9"});
    case Option::golf_match:
        return pick({"Stroke", "Match"});
    case Option::bowling_special:
        return pick({"Off", "Level 1", "Level 2", "Level 3"});
    case Option::bowling_rule:
        return pick({"10 pins", "9 pins", "Strike"});
    case Option::baseball_innings:
        return std::to_string(value + 1);
    case Option::baseball_mercy:
    case Option::tennis_tie_break:
        return pick({"Off", "On"});
    case Option::baseball_level:
    case Option::tennis_level:
        return std::to_string(value + 1) + " of 5"; // the original's 1 to 5
    case Option::tennis_players:
        return pick({"Singles", "Doubles"});
    case Option::tennis_court:
        return pick({"Clay", "Grass", "Hard"});
    case Option::tennis_games:
        return std::to_string(value + 2);
    case Option::tennis_sets:
        return "Best of " + std::to_string(1 + 2 * value);
    case Option::billiards_racks:
        return "Best of " + std::to_string(1 + 2 * value);
    case Option::billiards_rule:
        return pick({"9-ball", "Japan 9-ball", "Rotation", "8-ball", "Ladder"});
    case Option::billiards_level:
        return pick({"Easy", "Normal", "Hard", "Harder", "Best"});
    case Option::billiards_way:
        return pick({"Two sides", "All at once"});
    case Option::fight_wins:
        return std::to_string(value + 1);
    case Option::fight_time:
        return std::to_string(fight_seconds(world.fight_rules)) + " seconds";
    case Option::fight_stage:
        return pick({"In turn", "Jungle", "Ice", "UFO"});
    case Option::fight_fill:
        return pick({"None", "Up to 4", "Up to 6", "Up to 8"});
    case Option::race_mode:
        return pick({"One track", "Grand Prix", "Time Attack"});
    case Option::race_track:
        return race_track_name(world.game, value);
    case Option::race_laps:
        return std::to_string(world.race_rules.laps[world.race_rules.track % race_tracks]);
    case Option::dogfight_minutes:
        return std::to_string(dogfight_minutes(world.dogfight_rules)) + " minutes";
    case Option::dogfight_mode:
        return pick({"Normal", "Survival"});
    case Option::dogfight_stage:
        return pick({"Stage 1", "Stage 2", "Stage 3"});
    case Option::dogfight_fill:
        return pick({"None", "Up to 4", "Up to 6", "Up to 8"});
    case Option::soccer_mode:
        return pick({"Exhibition", "Tournament", "PK battle"});
    case Option::soccer_time:
        return std::to_string(soccer_half_seconds(world.soccer_rules) / 30) + " min";
    case Option::soccer_penalties:
        return pick({"Off", "On"});
    case Option::soccer_level:
        return std::to_string(value + 1) + " of 6"; // the original's 6 speeds
    case Option::soccer_team_a:
    case Option::soccer_team_b:
        return pick({"AiAi", "MeeMee", "Baby", "GonGon"});
    case Option::soccer_teams:
        return pick({"Split", "All vs COM"});
    case Option::boat_mode:
        return pick({"One course", "Grand Prix"});
    case Option::boat_course:
        return pick({"Flower Garden Side", "Woody Arch River", "Water Dragon Route"});
    case Option::boat_laps:
        return std::to_string(value + 1);
    case Option::count:
        break;
    }
    return "";
}

// decomp: the menus' descriptions where there were some (sel_ngc_rel_3's descTextsEn)
const char* option_words(const World& world, Option option) {
    switch (option) {
    case Option::course_mode:
        switch (world.rush.next) {
        case CourseMode::original:
            return "Everyone to the goal, from the next stage";
        case CourseMode::rush:
            return "Best time, retry all you like, from the next stage";
        case CourseMode::race:
            return "First through the goal wins, from the next stage";
        }
        return "";
    case Option::multi_ball:
        return "Many monkeys on one stick; the stage starts again";
    case Option::glove:
        return world.glove_toy == glove_each_picks ? "Each player picks it on their Monkey page"
                                                   : "{accept} punches the other balls";
    case Option::bumping:
        return "Balls knock each other about";
    case Option::fall_out:
        return world.party_fall_out == FallOut::fast ? "Everyone is back after a third of FALL OUT"
                                                     : "Everyone watches the whole FALL OUT";
    case Option::invasions:
        return "Strangers may invade your games";
    case Option::bot_invaders:
        return "The game sends its own invaders, now and then";
    case Option::turns:
        return "Everyone at once, or one after the other";
    case Option::target_rounds:
        return "How many rounds";
    case Option::bowling_kind:
        return "Ten frames, or the ten patterns";
    case Option::golf_holes:
        return "How many holes";
    case Option::golf_match:
        return "Stroke play, or match play hole by hole (two players)";
    case Option::bowling_special:
        return "Each frame the lane takes a new shape";
    case Option::bowling_rule:
        return "Ten pins; nine, a different one missing each frame; or Strike: twenty frames of one ball";
    case Option::baseball_innings:
        return "Innings to play; level after them, extra innings";
    case Option::baseball_mercy:
        return "Ten runs ahead ends it early";
    case Option::baseball_level:
    case Option::tennis_level:
        return "How well the computer plays";
    case Option::tennis_players:
        return "With three or fewer: one or two a side";
    case Option::tennis_court:
        return "How the ball bounces";
    case Option::tennis_games:
        return "Games to win a set";
    case Option::tennis_sets:
        return "Sets to play";
    case Option::tennis_tie_break:
        return "A tie-break when the games are level";
    case Option::billiards_racks:
        return "Racks to play";
    case Option::billiards_rule:
        return "Nine-ball, nine-ball for points, rotation, eight-ball, or the computer ladder";
    case Option::billiards_level:
        return "How well the computer plays";
    case Option::billiards_way:
        return "Two sides take turns, or everyone shoots at once";
    case Option::fight_wins:
        return "Rounds won to win the match";
    case Option::fight_time:
        return "How long a round lasts";
    case Option::fight_stage:
        return "Where to fight";
    case Option::fight_fill:
        return "The computer makes up the numbers";
    case Option::race_mode: {
        static const char* const modes[3] = {"Pick a track and race", "Race every track; points add up",
                                              "Race the clock, alone or together"};
        return modes[static_cast<int>(world.race_rules.mode) % 3];
    }
    case Option::race_track:
        return "Where to race";
    case Option::dogfight_minutes:
        return "How long the match lasts";
    case Option::dogfight_mode:
        return world.dogfight_rules.survival ? "The last one flying wins, from the next match"
                                             : "Most points when time is up, from the next match";
    case Option::dogfight_stage:
        return "Where to fly, from the next match";
    case Option::dogfight_fill:
        return "The computer makes up the numbers";
    case Option::soccer_mode:
        return world.soccer_rules.mode == 1   ? "Beat four computer teams in a row, from the next match"
               : world.soccer_rules.mode == 2 ? "Straight to penalties, from the next match"
                                               : "One match, from the next match";
    case Option::soccer_time:
        return "How long the match lasts, two halves";
    case Option::soccer_penalties:
        return world.soccer_rules.penalties ? "A draw goes to penalties" : "A draw plays on to a golden goal";
    case Option::soccer_level:
        return "How quickly the computer thinks";
    case Option::soccer_team_a:
    case Option::soccer_team_b:
        return "Whose monkeys play, and their formation";
    case Option::soccer_teams:
        return world.soccer_rules.teams ? "Everyone on one team, from the next match"
                                        : "Players split into two teams, from the next match";
    case Option::race_laps:
        return "How many times round the track";
    case Option::race_computers:
        return "The computer races where nobody is";
    case Option::race_handicap:
        return "Who is behind rolls a little faster";
    case Option::race_items:
        return "Item boxes on the track";
    case Option::boat_mode:
        return world.boat_rules.mode == BoatMode::grand_prix ? "Row all three courses; points add up"
                                                             : "Pick a course and race";
    case Option::boat_course:
        return "Where to row";
    case Option::boat_laps:
        return "Times round; Water Dragon Route goes one way";
    case Option::boat_computers:
        return "The computer rows where nobody is, up to 8 boats";
    case Option::boat_items:
        return "Item boxes float down the course";
    case Option::boat_catch_up:
        return "Who is behind rows a little harder";
    case Option::shot_course:
        return "Where the ride goes";
    case Option::shot_reload:
        return "The gun fills itself when it is empty; else {cancel}";
    case Option::shot_items:
        return "Shot things drop power-ups";
    case Option::count:
        break;
    }
    return "";
}

Icon option_icon(Option option) {
    switch (option) {
    case Option::course_mode:
    case Option::race_mode:
    case Option::boat_mode:
        return Icon::mode;
    case Option::multi_ball:
        return Icon::balls;
    case Option::glove:
        return Icon::glove;
    case Option::bumping:
        return Icon::bump;
    case Option::fall_out:
        return Icon::retry;
    case Option::invasions:
    case Option::bot_invaders:
        return Icon::invade;
    case Option::turns:
    case Option::billiards_way:
    case Option::fight_fill:
    case Option::race_computers:
    case Option::dogfight_fill:
    case Option::boat_computers:
        return Icon::players;
    case Option::target_rounds:
        return Icon::target;
    case Option::bowling_kind:
    case Option::bowling_special:
    case Option::bowling_rule:
        return Icon::pins;
    case Option::golf_holes:
    case Option::golf_match:
    case Option::fight_stage:
    case Option::race_track:
    case Option::dogfight_stage:
    case Option::boat_course:
    case Option::shot_course:
        return Icon::flag;
    case Option::billiards_racks:
    case Option::billiards_rule:
        return Icon::pool;
    case Option::baseball_innings:
    case Option::tennis_games:
    case Option::tennis_sets:
        return Icon::flag;
    case Option::baseball_mercy:
    case Option::tennis_tie_break:
        return Icon::rules;
    case Option::baseball_level:
    case Option::tennis_level:
        return Icon::enhancements;
    case Option::tennis_players:
        return Icon::players;
    case Option::tennis_court:
        return Icon::mode;
    case Option::billiards_level:
        return Icon::enhancements;
    case Option::fight_wins:
        return Icon::leaderboards;
    case Option::fight_time:
    case Option::dogfight_minutes:
    case Option::soccer_time:
        return Icon::clock;
    case Option::soccer_teams:
        return Icon::players;
    case Option::soccer_mode:
        return Icon::mode;
    case Option::soccer_penalties:
        return Icon::rules;
    case Option::soccer_level:
        return Icon::enhancements;
    case Option::soccer_team_a:
    case Option::soccer_team_b:
        return Icon::monkey;
    case Option::dogfight_mode:
        return Icon::mode;
    case Option::race_laps:
    case Option::boat_laps:
        return Icon::laps;
    case Option::race_handicap:
    case Option::boat_catch_up:
        return Icon::skip;
    case Option::race_items:
    case Option::boat_items:
    case Option::shot_reload:
    case Option::shot_items:
        return Icon::items;
    case Option::count:
        break;
    }
    return Icon::none;
}

void draw_option_row(Canvas& canvas, const World& world, Option option, float x, float y, bool picked, float alpha) {
    constexpr float width = option_row_width, height = option_row_height;
    draw_wood(canvas, x - width / 2, y - height / 2, width, height, alpha);
    const float left = x - width / 2;
    Colour label = picked ? ui_bright : ui_dull;
    label.a = alpha;
    // the words leave the row's wood a margin above and below
    static constexpr float scale = 0.72f, label_most = 130, arrow_room = 24, edge = 8, least = 120;
    const std::string& label_text = option_label(option);
    draw_words_fit(canvas, label_text, left + 14, y, Align::left_centre, label, scale, label_most);
    // the value and its arrows: about x + 70, or against the right edge when long, never into the label
    const std::string& text = option_text(world, option);
    const float label_end = left + 14 + std::min(text_width(Font::text, label_text) * scale, label_most) + 8;
    const float right = x + width / 2 - edge;
    const float words = text_width(Font::text, text) * scale;
    const float column = std::min(std::max(words + 2 * arrow_room, least), right - label_end);
    const float middle = std::min(x + 70, right - column / 2);
    Colour value = picked ? Colour{1, 1, 1, 1} : Colour{0.8f, 0.8f, 0.75f, 1};
    value.a = alpha;
    draw_words_fit(canvas, text, middle, y, Align::centre, value, scale, column - 2 * arrow_room);
    if (!picked) {
        return;
    }
    for (const float side : {-1.0f, 1.0f}) {
        Look arrow;
        arrow.x = middle + side * (column - arrow_room) / 2;
        arrow.y = y;
        arrow.align = Align::centre;
        arrow.turn = side * 90;
        arrow.scale_x = arrow.scale_y = 0.8f;
        arrow.colour = ui_bright;
        arrow.colour.a = alpha;
        draw_bitmap(canvas, bmp_how_cont_arrow, arrow);
    }
}
