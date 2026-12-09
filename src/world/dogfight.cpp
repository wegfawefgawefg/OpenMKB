// Monkey Dogfight's match: who flies, the clock or Survival, the points, the results.
// decomp2: dogfight.c
#include "world/dogfight.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/game_data.hpp"
#include "world/step.hpp"
#include "world/commend_games.hpp"
#include "world/world.hpp"

#include <algorithm>
#include <cstring>

static constexpr int results_steps = 1800;
static constexpr int most_points = 9999999;

void add_dogfight_cue(World& world, DogfightCue cue, int player, Vec3 pos, int more) {
    add_cue(world, CueKind::dogfight, player, static_cast<int>(cue) | more << 8, pos);
}

static void say(World& world, DogfightCue cue, int more = 0) {
    add_dogfight_cue(world, cue, 0, {}, more);
}

int dogfight_minutes(const DogfightRules& rules) {
    static constexpr int minutes[] = {3, 5, 10};
    return minutes[rules.minutes % 3];
}

int dogfight_fill(const DogfightRules& rules) {
    static constexpr int counts[] = {0, 4, 6, 8};
    return counts[rules.fill % 4];
}

// decomp2: dogfightStageIds
int dogfight_stage_id(int stage) {
    static constexpr int ids[dogfight_stages] = {0x98, 0x99, 0x9A};
    return ids[stage % dogfight_stages];
}

int pilot_count(const World& world) {
    int count = 0;
    for (const Pilot& pilot : world.dogfight.pilots) {
        count += pilot.in;
    }
    return count;
}

void start_dogfight(World& world) {
    std::memset(static_cast<void*>(&world.dogfight), 0, sizeof world.dogfight);
    world.dogfight.stage = static_cast<std::uint8_t>(world.dogfight_rules.stage % dogfight_stages);
    world.screen = Screen::dogfight;
}

// points count into the score over `steps`, and pop up for a second. decomp2: dogfight_bank_points
void give_points(World& world, int player, int points, int steps) {
    Pilot& pilot = world.dogfight.pilots[player];
    pilot.uncounted += points;
    pilot.popup = points;
    pilot.popup_steps = 60;
    pilot.count_steps = static_cast<std::int16_t>(std::max<int>(pilot.count_steps, steps));
}

// decomp2: dogfight_update_scores
static void count_points(World& world) {
    for (Pilot& pilot : world.dogfight.pilots) {
        if (pilot.uncounted > 0) {
            const int step = pilot.count_steps <= 0 ? pilot.uncounted
                                                    : std::max(pilot.uncounted / pilot.count_steps, 1);
            pilot.uncounted -= step;
            pilot.score = std::min(pilot.score + step, most_points);
        }
        if (pilot.count_steps > 0) {
            pilot.count_steps -= 1;
        }
        if (pilot.popup_steps > 0) {
            pilot.popup_steps -= 1;
        }
        if (pilot.hit_steps > 0 && ++pilot.hit_steps > 180) {
            pilot.hit_steps = 0;
        }
    }
}

// the computer's monkey, in a colour nobody has
static void dress_computer(World& world, int index) {
    Player& player = world.players[index];
    player.monkey = static_cast<std::uint8_t>(index % 4);
    player.ball_colour = static_cast<std::uint8_t>(index);
    for (int tries = 0; tries < 10; ++tries) {
        bool taken = false;
        for (int i = 0; i < max_players; ++i) {
            const bool there = world.players[i].here || world.dogfight.pilots[i].in;
            taken |= i != index && there && world.players[i].ball_colour == player.ball_colour;
        }
        if (!taken) {
            return;
        }
        player.ball_colour = static_cast<std::uint8_t>((player.ball_colour + 1) % 10);
    }
}

static void enter_pilot(World& world, int index, bool computer) {
    Pilot& pilot = world.dogfight.pilots[index];
    pilot = {};
    pilot.in = 1;
    pilot.computer = computer;
    if (computer) {
        dress_computer(world, index);
    }
    place_pilot(world, index);
    if (world.dogfight.phase == DogfightPhase::play) {
        pilot.flying = 1;
    }
}

// who has come and gone: the computer flies on for whoever goes, whoever comes takes one over
static void keep_pilots(World& world) {
    for (int i = 0; i < max_players; ++i) {
        Pilot& pilot = world.dogfight.pilots[i];
        const bool here = plays(world.players[i]);
        if (here && pilot.in) {
            pilot.computer = 0;
        } else if (here) {
            enter_pilot(world, i, false);
        } else if (pilot.in && !pilot.computer) {
            if (dogfight_fill(world.dogfight_rules) > 0) {
                pilot.computer = 1;
                dress_computer(world, i);
            } else {
                pilot = {};
                world.balls[i] = {};
            }
        }
    }
}

// decomp2: dogfight_reset (the COM flag); one alone always has company
static void fill_up(World& world) {
    int people = 0;
    for (int i = 0; i < max_players; ++i) {
        people += plays(world.players[i]);
        if (plays(world.players[i])) {
            enter_pilot(world, i, false);
        }
    }
    const int want = std::max(dogfight_fill(world.dogfight_rules), people <= 1 ? 4 : 0);
    for (int i = 0; i < max_players && pilot_count(world) < want; ++i) {
        if (!world.dogfight.pilots[i].in) {
            enter_pilot(world, i, true);
        }
    }
}

// decomp2: dogfight_round_start, dogfight_turn_start
static void start_match(World& world, const Stage& stage) {
    Dogfight& fight = world.dogfight;
    world.started_game = world.game = Game::two;
    world.started_stage = world.stage = stage.id;
    world.phase = StagePhase::play;
    world.end = StageEnd::none;
    world.ready_steps = 0;
    world.stage_time = 0;
    world.clock = clock_steps;
    world.starts += 1;
    world.groups = {};
    world.balls = {};
    world.bananas_taken = {};
    reset_groups(world, stage);
    step_groups(world, stage);
    fight.pilots = {};
    fight.shots = {};
    fight.phase = DogfightPhase::ready;
    fight.steps = 0;
    fight.survival_steps = 0;
    fight.clock_start = fight.clock = world.dogfight_rules.survival ? 0 : dogfight_minutes(world.dogfight_rules) * 3600;
    fill_up(world);
    place_dogfight_items(world);
    say(world, DogfightCue::ready);
}

int dogfight_standings(const World& world, std::array<int, max_players>& order) {
    const Dogfight& fight = world.dogfight;
    int count = 0;
    for (int i = 0; i < max_players; ++i) {
        if (fight.pilots[i].in) {
            order[count++] = i;
        }
    }
    const bool survival = world.dogfight_rules.survival != 0;
    std::stable_sort(order.begin(), order.begin() + count, [&](int a, int b) {
        const Pilot& one = fight.pilots[a];
        const Pilot& two = fight.pilots[b];
        if (survival && one.out != two.out) {
            return two.out != 0;
        }
        if (survival && one.out && one.out_time != two.out_time) {
            return one.out_time > two.out_time;
        }
        if (one.score + one.uncounted != two.score + two.uncounted) {
            return one.score + one.uncounted > two.score + two.uncounted;
        }
        return a < b;
    });
    return count;
}

static void rank_pilots(World& world) {
    std::array<int, max_players> order = {};
    const int count = dogfight_standings(world, order);
    for (int i = 0; i < count; ++i) {
        world.dogfight.pilots[order[i]].rank = static_cast<std::uint8_t>(i);
    }
}

// decomp2: dogfight_fight (Survival): the last one flying wins
static void step_survival(World& world) {
    Dogfight& fight = world.dogfight;
    fight.survival_steps += 1;
    int out = 0;
    for (Pilot& pilot : fight.pilots) {
        if (!pilot.in) {
            continue;
        }
        if (!pilot.out && (pilot.down || pilot.in_sea) && pilot.gone_steps >= 60) {
            pilot.out = 1;
            pilot.out_time = fight.survival_steps;
            pilot.flying = 0;
        }
        out += pilot.out;
    }
    if (out >= pilot_count(world) - 1) {
        fight.phase = DogfightPhase::time_up;
        fight.steps = 0;
        say(world, DogfightCue::time_up);
    }
}

// decomp2: dogfight_fight (the clock)
static void step_clock(World& world) {
    Dogfight& fight = world.dogfight;
    if (fight.clock > 0) {
        fight.clock -= 1;
        for (int left = 5; left >= 1; --left) {
            if (fight.clock == 60 * (left + 1) - 10) {
                say(world, DogfightCue::count, left);
            }
        }
        return;
    }
    fight.phase = DogfightPhase::time_up;
    fight.steps = 0;
    say(world, DogfightCue::time_up);
}

static bool anyone_pressed_a(const World& world) {
    for (const Player& player : world.players) {
        if (player.here && (player.input.held & ~player.last_input.held & button_a) != 0) {
            return true;
        }
    }
    return false;
}

static void step_phase(World& world) {
    Dogfight& fight = world.dogfight;
    fight.steps += 1;
    switch (fight.phase) {
    case DogfightPhase::ready:
        if (fight.steps >= dogfight_ready_steps) {
            fight.phase = DogfightPhase::play;
            fight.steps = 0;
            for (Pilot& pilot : fight.pilots) {
                pilot.flying = pilot.in && !pilot.out;
            }
            say(world, DogfightCue::go);
        }
        break;
    case DogfightPhase::play:
        if (world.dogfight_rules.survival) {
            step_survival(world);
        } else {
            step_clock(world);
        }
        break;
    case DogfightPhase::time_up:
        if (fight.steps >= dogfight_end_steps) {
            for (Pilot& pilot : fight.pilots) {
                pilot.score = std::min(pilot.score + pilot.uncounted, most_points);
                pilot.uncounted = 0;
            }
            fight.phase = DogfightPhase::results;
            fight.steps = 0;
            say(world, DogfightCue::results);
            ask_party_record(world);
        }
        break;
    case DogfightPhase::results:
        if (step_party_commend(world)) {
            break;
        }
        if (fight.steps > results_steps || (fight.steps > 90 && anyone_pressed_a(world))) {
            if (!start_party_commend(world)) {
                go_to_menu(world);
            }
        }
        break;
    }
}

// the pilot's controls for this step: the pad's, or the computer's
static void read_pad(World& world, int index) {
    Pilot& pilot = world.dogfight.pilots[index];
    if (pilot.computer) {
        think_pilot(world, index);
        return;
    }
    const Player& player = world.players[index];
    const PadInput& input = player.input;
    pilot.stick_x = input.stick_x / 60.0f;
    pilot.stick_y = input.stick_y / 60.0f;
    const bool accel = (input.held & button_r) != 0;
    const bool brake = (input.held & button_l) != 0;
    pilot.throttle = accel == brake ? 0.0f : accel ? 1.0f : -1.0f;
    pilot.fire = (input.held & button_a) != 0;
    pilot.launch = (input.held & ~player.last_input.held & button_b) != 0;
}

void step_dogfight(World& world, GameData& data) {
    Dogfight& fight = world.dogfight;
    const Stage* found = find_stage(data, Game::two, dogfight_stage_id(fight.stage));
    if (!found) {
        return;
    }
    const Stage& stage = *found;
    if (world.started_stage != stage.id || world.started_game != Game::two) {
        start_match(world, stage);
    } else {
        keep_pilots(world);
        step_phase(world);
        if (world.screen != Screen::dogfight) {
            return;
        }
    }
    world.stage_time += 1;
    step_groups(world, stage);
    count_points(world);
    // decomp2: dogfight_ball_frame_callback: the shots, then the bumps
    step_shots(world, stage);
    bump_pilots(world);
    for (int i = 0; i < max_players; ++i) {
        if (fight.pilots[i].in) {
            read_pad(world, i);
            fly_pilot(world, stage, i);
            step_weapons(world, i);
        }
    }
    step_dogfight_items(world);
    rank_pilots(world);
    // everyone's camera; whoever only watches follows the leader of the match
    int leader = 0;
    for (int i = 0; i < max_players; ++i) {
        if (fight.pilots[i].in && fight.pilots[i].rank == 0) {
            leader = i;
        }
    }
    for (int i = 0; i < max_players; ++i) {
        step_pilot_camera(world, i, fight.pilots[i].in ? i : leader);
    }
}

bool dogfight_is_sound(const World& world) {
    const Dogfight& fight = world.dogfight;
    if (static_cast<int>(fight.phase) > static_cast<int>(DogfightPhase::results) ||
        fight.stage >= dogfight_stages || fight.item_count > max_dogfight_items) {
        return false;
    }
    for (const Pilot& pilot : fight.pilots) {
        for (const std::int8_t lock : pilot.locks) {
            if (lock < -1 || lock >= max_players) {
                return false;
            }
        }
        if (pilot.sight < -1 || pilot.sight >= max_players || pilot.shot_by < -1 ||
            pilot.shot_by >= max_players || pilot.com_target < -1 || pilot.com_target >= max_players ||
            pilot.com_skill < 0 || pilot.com_skill > 2) {
            return false;
        }
    }
    for (const DogfightShot& shot : fight.shots) {
        if (shot.owner < 0 || shot.owner >= max_players || shot.target < -1 || shot.target >= max_players) {
            return false;
        }
    }
    for (const DogfightItem& item : fight.items) {
        if (static_cast<int>(item.kind) > static_cast<int>(DogfightItemKind::missiles)) {
            return false;
        }
    }
    return true;
}
