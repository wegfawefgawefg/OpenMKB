// The prize-giving's setup in each game 2 party game that ends in it after its results: who stands
// on which podium, where in the stage, the message and the way out, as each game's own call does.
// Soccer, Shot, Race 2 and Boat set theirs up in their own files.
#include "world/commend_games.hpp"

#include "math/trig.hpp"
#include "world/baseball.hpp"
#include "world/billiards.hpp"
#include "world/bowling.hpp"
#include "world/commend.hpp"
#include "world/dogfight.hpp"
#include "world/fight.hpp"
#include "world/golf.hpp"
#include "world/name_entry.hpp"
#include "world/name_entry2.hpp"
#include "world/step.hpp"
#include "world/target.hpp"
#include "world/tennis.hpp"
#include "world/world.hpp"

#include <algorithm>

namespace {

constexpr int black_fade = 60, white_fade = 60;
constexpr int record_wait_steps = 120; // game 1 Bowling's longest wait for the records' answers

std::int8_t monkey_of(const World& world, int player) {
    const Player& p = world.players[static_cast<std::size_t>(player & 7)];
    return static_cast<std::int8_t>((p.here ? p.monkey : player) & 3);
}

// each one's place: how many others have a better key (ties share a place)
void places_by(const int* key, const std::int8_t* chara, std::int8_t* rank) {
    for (int i = 0; i < max_players; ++i) {
        rank[i] = 0;
        if (chara[i] < 0) {
            continue;
        }
        int place = 0;
        for (int j = 0; j < max_players; ++j) {
            place += j != i && chara[j] >= 0 && key[j] > key[i];
        }
        rank[i] = static_cast<std::int8_t>(place);
    }
}

int counted(const std::int8_t* chara) {
    return static_cast<int>(std::count_if(chara, chara + max_players, [](std::int8_t c) { return c >= 0; }));
}

void start_by(World& world, const std::int8_t* chara, std::int8_t* rank) {
    start_commend(world, chara, rank, counted(chara) > 4 ? max_players : 4);
}

// a matrix of a turn about y, then a move, as the podiums' place
void place_turned_then_moved(World& world, int yaw, Vec3 move) {
    const float s = sine(yaw), c = cosine(yaw);
    commend_place(world, {move.x * c + move.z * s, move.y, move.z * c - move.x * s}, yaw);
}

// the one person playing, or -1
int lone_person(const World& world) {
    int lone = -1, count = 0;
    for (int i = 0; i < max_players; ++i) {
        if (plays(world.players[static_cast<std::size_t>(i)])) {
            lone = i;
            count += 1;
        }
    }
    return count == 1 ? lone : -1;
}

// a lone person's place in their machine's records: false for none (the original shows its
// ranking instead of the prize-giving), else the place on the podium
bool lone_place(const World& world, int lone, std::int8_t* rank) {
    const std::uint8_t answer = world.players[static_cast<std::size_t>(lone)].record;
    if (answer == record_none) {
        return false;
    }
    rank[lone] = static_cast<std::int8_t>(answer >= record_place ? answer - record_place : 0);
    return true;
}

// decomp2: dogfight.c dogfight_commend_start, dogfight_commend
void start_dogfight_commend(World& world) {
    const Dogfight& fight = world.dogfight;
    std::int8_t chara[max_players], rank[max_players];
    int key[max_players] = {};
    const bool survival = world.dogfight_rules.survival != 0;
    for (int i = 0; i < max_players; ++i) {
        const Pilot& pilot = fight.pilots[static_cast<std::size_t>(i)];
        chara[i] = -1;
        if (!pilot.in) {
            continue;
        }
        chara[i] = static_cast<std::int8_t>(monkey_of(world, i) | (pilot.computer ? commend_com : 0));
        key[i] = survival ? (pilot.out ? pilot.out_time : 0x7FFFFFFF) : pilot.score + pilot.uncounted;
    }
    places_by(key, chara, rank);
    start_by(world, chara, rank);
    switch (dogfight_stage_id(fight.stage)) {
    case 0x98:
        commend_place(world, {24, 70, 66}, -0x7000);
        break;
    case 0x99:
        commend_place(world, {0, 525, 394.5f}, -0x8000);
        world.commend.flags |= commend_coloured;
        world.commend.colour[0] = world.commend.colour[1] = world.commend.colour[2] = 0x1E;
        break;
    default:
        commend_place(world, {0, 147.5f, 394.5f}, -0x8000);
        break;
    }
    // A from dogfightTimer 60 (the 60th step); 0xD1 but for one person in the normal game (dogfightFlags 0x10,
    // the ranking after)
    const bool ranked = lone_person(world) >= 0 && !survival;
    commend_way_out(world, 59, ranked ? 0 : 0xD1, black_fade, false);
}

// decomp2: mini_fight_4.c fight_results_init: the most knockouts first, the rest last; the place by
// the stage's light (its theme's infLightRotY, from the disc: 19, 20 and 34)
void start_fight_commend(World& world) {
    const Fight& fight = world.fight;
    std::int8_t chara[max_players], rank[max_players];
    int best = -1;
    for (int i = 0; i < max_players; ++i) {
        const Fighter& f = fight.fighters[static_cast<std::size_t>(i)];
        if (f.in) {
            best = std::max(best, static_cast<int>(f.wins));
        }
    }
    for (int i = 0; i < max_players; ++i) {
        const Fighter& f = fight.fighters[static_cast<std::size_t>(i)];
        chara[i] = -1;
        rank[i] = 3;
        if (!f.in) {
            continue;
        }
        chara[i] = static_cast<std::int8_t>(monkey_of(world, i) | (f.computer ? commend_com : 0));
        rank[i] = static_cast<std::int8_t>(f.wins == best ? 0 : 3);
    }
    start_by(world, chara, rank);
    static constexpr int light_turns[3] = {0x6000, 0x2400, 0x6F00};
    place_turned_then_moved(world, light_turns[fight.stage % 3] - 0x2000, {0, 1.2f, -1});
    commend_way_out(world, 0, 0, black_fade, true);
}

// decomp2: mini_bowling.c bowl_results setup: no confetti, the letters dark and added
bool start_bowling_commend(World& world) {
    std::int8_t chara[max_players], rank[max_players];
    int key[max_players] = {};
    for (int i = 0; i < max_players; ++i) {
        chara[i] = -1;
        if (world.bowling.bowlers[static_cast<std::size_t>(i)].in && plays(world.players[static_cast<std::size_t>(i)])) {
            chara[i] = monkey_of(world, i);
            key[i] = bowler_points(world.bowling, i);
        }
    }
    places_by(key, chara, rank);
    // decomp2: alone, the place the score takes in the records, or the ranking
    const int lone = lone_person(world);
    if (lone >= 0 && chara[lone] >= 0 && !lone_place(world, lone, rank)) {
        return false;
    }
    start_by(world, chara, rank);
    commend_paper(world, 0);
    world.commend.flags |= commend_coloured;
    world.commend.colour[0] = world.commend.colour[1] = world.commend.colour[2] = 0x40;
    place_turned_then_moved(world, -0x8000, {0.5f, 0.809f, 5.0f});
    // decomp2: bowl_results: A once the visits are done and 480 steps gone goes straight to the ranking (its
    // own white in), no fade out
    commend_way_out(world, 480, 0, 1, false);
    return true;
}

// decomp2: mini_billiards.c: by racks won; the computer ladder's last round won: the four computers
// below the player's own podium, YOU WIN
void start_billiards_commend(World& world) {
    const Billiards& pool = world.billiards;
    std::int8_t chara[max_players], rank[max_players];
    int key[max_players] = {};
    std::fill(std::begin(chara), std::end(chara), static_cast<std::int8_t>(-1));
    int human = -1;
    for (int i = 0; i < max_players; ++i) {
        const Shooter& s = pool.shooters[static_cast<std::size_t>(i)];
        if (s.in) {
            chara[i] = monkey_of(world, i);
            key[i] = pool.together ? s.points * 100 + s.racks : pool.team_racks[s.team] * 100 + s.racks;
            human = human < 0 ? i : human;
        }
    }
    const Shooter& com = pool.shooters[computer];
    if (com.in) {
        const int slot = static_cast<int>(std::find(std::begin(chara), std::end(chara), -1) - std::begin(chara));
        if (slot < max_players) {
            chara[slot] = static_cast<std::int8_t>(((human >= 0 ? monkey_of(world, human) : 0) + 1) % 4 | commend_com);
            key[slot] = pool.team_racks[com.team] * 100 + com.racks;
        }
    }
    places_by(key, chara, rank);
    if (pool.ladder >= 4 && human >= 0 && rank[human] == 0) {
        std::int8_t coms[4] = {commend_com, commend_com | 1, commend_com | 2, commend_com | 3};
        std::int8_t low[4] = {3, 3, 3, 3};
        start_commend(world, coms, low, 4);
        add_commend_ape(world, monkey_of(world, human), 0, human);
        commend_message(world, commend_you_win);
    } else {
        start_by(world, chara, rank);
    }
    // decomp2: mini_billiards.c: in from white over 4; A (bil_wait_a, the visits over or not) past bilStateTimer
    // 120, or once the ladder's last round is shown; 0xD1, to white over 60 with the music
    commend_place(world, {0, 1, 0}, 0);
    world.commend.fade_in = 4;
    world.commend.white_in = 1;
    world.commend.flags |= commend_any_time;
    commend_way_out(world, (world.commend.flags & commend_extra) ? 240 : 120, 0xD1, white_fade, true);
}

// decomp2: mini_golf.c golf results (at the results stage's middle)
bool start_golf_commend(World& world) {
    const Golf& golf = world.golf;
    std::int8_t chara[max_players], rank[max_players];
    int key[max_players] = {};
    for (int i = 0; i < max_players; ++i) {
        chara[i] = -1;
        if (plays(world.players[static_cast<std::size_t>(i)])) {
            chara[i] = monkey_of(world, i);
            key[i] = -golf_total(golf, golf.golfers[static_cast<std::size_t>(i)], golf.first_hole, golf.hole);
        }
    }
    places_by(key, chara, rank);
    // decomp2: alone over 18 holes, the place in the records, or the ranking
    const int lone = lone_person(world);
    if (lone >= 0 && golf_records_kept(world) && !lone_place(world, lone, rank)) {
        return false;
    }
    start_by(world, chara, rank);
    // decomp2: mini_golf.c resultsStep 1: anyone's A once the visits are over, 0xD1, to white over 60 with the music
    commend_way_out(world, 0, 0xD1, white_fade, true);
    return true;
}

// decomp2: mini_pilot.c pilot2 results: by score, over the sea
bool start_target_commend(World& world) {
    std::int8_t chara[max_players], rank[max_players];
    int key[max_players] = {};
    for (int i = 0; i < max_players; ++i) {
        chara[i] = -1;
        if (plays(world.players[static_cast<std::size_t>(i)])) {
            chara[i] = monkey_of(world, i);
            key[i] = world.target.fliers[static_cast<std::size_t>(i)].score;
        }
    }
    places_by(key, chara, rank);
    // decomp2: pilot2RankPlace: alone, the place in the records, or the ranking
    const int lone = lone_person(world);
    if (lone >= 0 && !lone_place(world, lone, rank)) {
        return false;
    }
    start_by(world, chara, rank);
    commend_place(world, {0, 147.5f, 394.5f}, -0x8000);
    // decomp2: pilot2_commend: A from pilot2Timer 60 (the 60th step); 0xD1 with more than one player (modeCtrl.unk30)
    commend_way_out(world, 59, lone >= 0 ? 0 : 0xD1, black_fade, false);
    return true;
}

// decomp2: bb_game.c bb_result_set_teams, bb_result.c bb_result_init: one ape a side, the
// side's first player's (or a computer's), at (0, 1, -30) and turned round there (moved, then turned)
void start_baseball_commend(World& world) {
    const Baseball& ball = world.baseball;
    std::int8_t chara[max_players], rank[max_players];
    std::fill(std::begin(chara), std::end(chara), static_cast<std::int8_t>(-1));
    std::fill(std::begin(rank), std::end(rank), static_cast<std::int8_t>(0));
    int sides_people = 0;
    for (int side = 0; side < 2; ++side) {
        const BaseballSide& s = ball.sides[static_cast<std::size_t>(side)];
        sides_people += s.count > 0;
    }
    for (int side = 0; side < 2; ++side) {
        const BaseballSide& s = ball.sides[static_cast<std::size_t>(side)];
        const BaseballSide& other = ball.sides[static_cast<std::size_t>(1 - side)];
        chara[side] = s.count > 0 ? monkey_of(world, s.members[0])
                                  : static_cast<std::int8_t>(((other.count > 0 ? monkey_of(world, other.members[0]) : 0) + 1) % 4 | commend_com);
        rank[side] = static_cast<std::int8_t>(ball.winner == 2 || ball.winner == side ? 0 : 3);
    }
    start_commend(world, chara, rank, 4);
    const bool alone = sides_people < 2;
    const int human_side = ball.sides[0].count > 0 ? 0 : 1;
    if (ball.winner == 2) {
        commend_message(world, commend_congratulations);
    } else if (alone) {
        commend_message(world, ball.winner == human_side ? commend_you_win : commend_you_lose);
    } else {
        commend_message(world, commend_1p_wins + ball.winner);
    }
    commend_place(world, {0, 1, -30}, -0x8000);
    commend_way_out(world, 0, 0, 30, false);
}

// decomp2: tn_seq.c tn_seq_result steps 5-6: the winners first, the others last; YOU WIN if a
// person won, else YOU LOSE; beside the court
void start_tennis_commend(World& world) {
    const Tennis& tennis = world.tennis;
    std::int8_t chara[max_players], rank[max_players];
    std::fill(std::begin(chara), std::end(chara), static_cast<std::int8_t>(-1));
    std::fill(std::begin(rank), std::end(rank), static_cast<std::int8_t>(3));
    int people_won = 0, slot = 0;
    for (int i = 0; i < tennis.count && i < tennis_most && slot < max_players; ++i) {
        const TennisPlayer& p = tennis.players[static_cast<std::size_t>(i)];
        if (!p.in) {
            continue;
        }
        const bool com = p.player >= max_players;
        const int at = com ? slot : p.player;
        if (chara[at] >= 0) {
            continue;
        }
        chara[at] = static_cast<std::int8_t>(com ? (i & 3) | commend_com : monkey_of(world, p.player));
        rank[at] = static_cast<std::int8_t>(p.team == tennis.winner ? 0 : 3);
        people_won += !com && p.team == tennis.winner;
        while (slot < max_players && chara[slot] >= 0) {
            slot += 1;
        }
    }
    start_by(world, chara, rank);
    commend_message(world, people_won > 0 ? commend_you_win : commend_you_lose);
    const bool doubles = tennis.team_count[0] > 1 || tennis.team_count[1] > 1;
    place_turned_then_moved(world, -0x4000, {0, 0, 0});
    world.commend.place = {-11, doubles ? 0.3f : 0.525f, 0.5f};
    world.commend.fade_in = 60;
    // decomp2: tn_seq.c's commendTime counts once the visits are over, from 121 when no person won
    commend_way_out(world, people_won > 0 ? 420 : 420 - 121, 0, 30, false);
    world.commend.flags |= commend_wait_after;
}

} // namespace

// game 1's own place for the podiums, its way out and its looks, over what the shared setup made.
// decomp: mini_fight_4.c fight_results_init, mini_bowling.c bowl_results setup, mini_billiards.c
// bil_result, mini_golf.c golf results, mini_pilot.c pilot commend
static void game_one_commend(World& world) {
    Commend& commend = world.commend;
    commend.flags = static_cast<std::uint16_t>((commend.flags | commend_game_one) & ~commend_coloured);
    commend.colour[0] = commend.colour[1] = commend.colour[2] = 0xC0;
    switch (world.screen) {
    case Screen::fight:
        // by the stage's background: the jungle's and space's own spots, else turned from the light
        // (the ice ring's bg_ice light, 0x6000 by 0x6000, comes out at -0x4000)
        if (world.fight.stage == 0) {
            commend_place(world, {-3.75f, 0.15f, -0.5f}, 0x4000);
        } else if (world.fight.stage == 2) {
            commend_place(world, {4.25f, 0.15f, 0.5f}, -0x4000);
        } else {
            place_turned_then_moved(world, -0x4000, {0, 1.2f, -1});
        }
        commend_way_out(world, 0, 0, white_fade, true);
        break;
    case Screen::bowling:
        commend_paper(world, 0);
        place_turned_then_moved(world, -0x8000, {0.5f, 0.809f, 5.0f});
        // decomp: bowl_results: A once the visits are done and 480 steps gone opens the ranking at once
        commend_way_out(world, 480, 0, 1, false);
        break;
    case Screen::billiards:
        if (commend.flags & commend_extra) {
            commend_message(world, commend_1p_wins + std::clamp(static_cast<int>(commend.player[4]), 0, 3));
            commend_paper(world, 2);
        }
        commend_place(world, {0, 1, 0}, 0);
        commend.fade_in = 4;
        commend.white_in = 1;
        commend.flags |= commend_any_time; // bil_wait_a past bilStateTimer 600: the visits over or not
        commend_way_out(world, (commend.flags & commend_extra) ? 240 : 600, 0xD1, white_fade, true);
        break;
    case Screen::golf:
        commend_place(world, {0, 0, 0}, 0);
        commend_way_out(world, 0, 0xD1, white_fade, true);
        break;
    case Screen::target:
        commend_place(world, {0, 147.5f, 394.5f}, -0x8000);
        commend.flags |= commend_goes_alone; // pilot_commend: or pilotStateTimer past 1800
        commend_way_out(world, 59, 0, black_fade, false);
        break;
    default:
        break;
    }
}

// no prize-giving: the game's ranking in its place (Target 2's after black over 30), else the menus
static bool ranking_instead(World& world) {
    // decomp: bowl_game_end: game 1 alone with no place: its ranking at once, no podium
    if (const int mode = party_ranking1_mode(world); mode >= 0) {
        start_party_ranking1(world, mode);
        return true;
    }
    const int type = party_ranking_type(world);
    if (type == 0) {
        return false;
    }
    if (world.screen == Screen::target) {
        world.names2.lead = party_ranking_lead; // decomp2: pilot2_results' PILOT2_STATE_RANKING_FADE
        return true;
    }
    start_party_ranking(world, type); // decomp2: bowl_results (at once), mini_golf.c state 0x4000
    return true;
}

bool start_party_commend(World& world) {
    Game game = Game::two;
    switch (world.screen) {
    case Screen::dogfight:
        start_dogfight_commend(world);
        break;
    case Screen::fight:
        game = world.fight.game;
        start_fight_commend(world);
        break;
    case Screen::bowling:
        game = world.bowling.game;
        if (!start_bowling_commend(world)) {
            return ranking_instead(world);
        }
        break;
    case Screen::billiards:
        game = world.billiards.game;
        start_billiards_commend(world);
        break;
    case Screen::golf:
        game = world.golf.game;
        if (!start_golf_commend(world)) {
            return ranking_instead(world);
        }
        break;
    case Screen::target:
        game = world.target.game;
        if (!start_target_commend(world)) {
            return ranking_instead(world);
        }
        break;
    case Screen::baseball:
        start_baseball_commend(world);
        break;
    case Screen::tennis:
        start_tennis_commend(world);
        break;
    default:
        return false;
    }
    if (game == Game::one) {
        game_one_commend(world);
    }
    return world.commend.count > 0;
}

// the games' own sounds once the visits are over, by the message's step (before it counts this one)
static void party_commend_sounds(World& world) {
    const Commend& commend = world.commend;
    if (!commend_visits_done(commend)) {
        return;
    }
    const auto play = [&](int id) { add_cue(world, CueKind::commend, world.leader, id, {}); };
    const int at = commend.timer;
    if (world.screen == Screen::tennis) {
        // decomp2: tn_seq.c step 6: commendTime counts from 0 if a person won (a cheer at 121, a
        // word at 241), else from 121 (only the word)
        const bool people_won = commend.message == commend_you_win;
        if (people_won && at == 120) {
            play(0x7E | commend_cue_tennis);
        }
        if (at == (people_won ? 240 : 119)) {
            play((people_won ? 0x80 : 0x82) | commend_cue_tennis);
        }
    } else if (world.screen == Screen::baseball) {
        // decomp2: bb_result.c bb_result_main: the jingle as its timer reaches 1, the call at 120
        const int message = commend.message;
        if (at == 0) {
            play((message == commend_you_lose ? 0x5A : 0x57) | commend_cue_baseball);
        }
        if (at == 119 && (message == commend_you_win || message == commend_1p_wins || message == commend_1p_wins + 1)) {
            play((message == commend_you_win ? 0x58 : message == commend_1p_wins ? 0x53 : 0x54) | commend_cue_baseball);
        }
    }
}

// someone's machine hasn't answered where their result ranks yet
static bool records_asked(const World& world) {
    for (const Player& player : world.players) {
        if (plays(player) && player.record == record_asked) {
            return true;
        }
    }
    return false;
}

bool step_party_commend(World& world) {
    if (world.ranking1.on) {
        if (step_party_ranking1(world)) {
            world.ranking1.on = 0;
            go_to_menu(world);
        }
        return true;
    }
    if (world.names2.lead > 0 && world.screen == Screen::target && !commend_shown(world)) {
        world.names2.lead -= 1;
        if (world.names2.lead == 0) {
            start_party_ranking(world, party_ranking_type(world));
        }
        return true;
    }
    // decomp: bowl_game_end: game 1's Bowling goes from the card straight to the prize-giving, no results list,
    // once the machines have said where their results rank (ours waits up to two seconds for them)
    if (world.screen == Screen::bowling && world.bowling.game == Game::one && world.bowling.phase == BowlingPhase::results &&
        !commend_shown(world)) {
        if (!records_asked(world) || world.bowling.steps > record_wait_steps) {
            if (!start_party_commend(world)) {
                go_to_menu(world);
            }
        }
        return true;
    }
    if (!commend_shown(world)) {
        return false;
    }
    party_commend_sounds(world);
    if (step_commend(world)) {
        // decomp2: pilot2_commend, bowl_results, golf resultsStep 2, dogfight_commend: on to the ranking
        // (decomp: game 1's bowl_results: mini_ranking_enter_records, mini_ranking_open)
        const int type = party_ranking_type(world);
        if (const int mode = party_ranking1_mode(world); mode >= 0) {
            start_party_ranking1(world, mode);
        } else if (type != 0) {
            start_party_ranking(world, type);
        } else {
            go_to_menu(world);
        }
    }
    return true;
}

bool golf_records_kept(const World& world) {
    const Golf& golf = world.golf;
    return golf.game == Game::two && !golf.match && golf.first_hole == 0 && golf.last_hole == golf_holes - 1;
}

// decomp2: mini_bowling.c, mini_golf.c, mini_pilot.c, dogfight.c: fn_1_11E1C0 for a lone player
void ask_party_record(World& world) {
    const int lone = lone_person(world);
    for (int i = 0; i < max_players; ++i) {
        world.players[static_cast<std::size_t>(i)].record = record_unasked;
    }
    world.names2.lead = 0;
    // decomp2: Bowling 2 and Golf 2's ranking takes every player's result (fn_1_11DF64 with playerCount)
    // decomp: game 1's bowl_results: everyone's goes in too (mini_ranking_enter_records with playerCount)
    const bool everyone = world.screen == Screen::bowling ||
                          (world.screen == Screen::golf && golf_records_kept(world));
    if (everyone) {
        for (int i = 0; i < max_players; ++i) {
            Player& player = world.players[static_cast<std::size_t>(i)];
            player.record = plays(player) ? record_asked : record_unasked;
        }
        return;
    }
    bool kept = false;
    switch (world.screen) {
    case Screen::golf:
        kept = golf_records_kept(world);
        break;
    case Screen::target:
        kept = world.target.game == Game::two;
        break;
    case Screen::dogfight:
        kept = !world.dogfight_rules.survival; // dogfightMode 0
        break;
    default:
        break;
    }
    if (lone >= 0 && kept) {
        world.players[static_cast<std::size_t>(lone)].record = record_asked;
    }
}
