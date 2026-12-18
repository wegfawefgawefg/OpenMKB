// A game of Monkey Fight: its rounds. decomp: mini_fight_4.c
#include "world/fight.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/game_data.hpp"
#include "world/commend_games.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <cstring>

static constexpr int intro_steps = 600;
static constexpr int round_voice_step = 15;
static constexpr int sudden_steps = 180;
static constexpr int round_end_steps = 480;
static constexpr int bell_every = 19;
static constexpr int first_bell = 9;
static constexpr int over_step = first_bell + fight_bells * bell_every + bell_every;
static constexpr int cheer_step = rise_steps;
static constexpr int results_steps = 1200;

void add_fight_cue(World& world, FightCue cue, int player, Vec3 pos, int more) {
    add_cue(world, CueKind::fight, player, static_cast<int>(cue) | more << 8, pos);
}

static void say(World& world, FightCue cue, int more = 0) {
    add_fight_cue(world, cue, 0, {}, more);
}

void start_fight(World& world) {
    std::memset(static_cast<void*>(&world.fight), 0, sizeof world.fight);
    world.fight.game = world.game;
    world.screen = Screen::fight;
}

static void go_to(Fight& fight, FightPhase phase) {
    fight.phase = phase;
    fight.steps = 0;
}

static bool pressed_a(const World& world, int player) {
    const Player& one = world.players[player];
    return one.here && (one.input.held & ~one.last_input.held & button_a) != 0;
}

// a ball nobody can see yet
static void hide_fighter(World& world, const Stage& stage, int index) {
    Fighter& fighter = world.fight.fighters[index];
    fighter.state = FighterState::hidden;
    fighter.state_steps = 0;
    Ball& ball = world.balls[index];
    ball = {};
    ball.used = 1;
    ball.player = static_cast<std::uint8_t>(index);
    ball.pos = fight_start(stage, fighter.place);
    ball.prev_pos = ball.pos;
    ball.transform = ball.prev_transform = translation(ball.pos);
    ball.spin = {0, 0, 0, 1};
    ball.monkey = {0, 0, 0, 1};
    world.players[index].phase = PlayerPhase::waiting;
    world.players[index].tilt_x = world.players[index].tilt_z = 0;
}

// the computer's monkey, in a color nobody has
static void dress_computer(World& world, int index) {
    Player& player = world.players[index];
    player.monkey = static_cast<std::uint8_t>(std::min(static_cast<int>(random_part(world) * 4), 3));
    player.ball_colour = static_cast<std::uint8_t>(index);
    for (int tries = 0; tries < 10; ++tries) {
        bool taken = false;
        for (int i = 0; i < max_players; ++i) {
            const bool there = world.players[i].here || world.fight.fighters[i].in;
            taken |= i != index && there && world.players[i].ball_colour == player.ball_colour;
        }
        if (!taken) {
            return;
        }
        player.ball_colour = static_cast<std::uint8_t>((player.ball_colour + 1) % 10);
    }
}

static void enter_fighter(World& world, int index, bool computer) {
    Fighter& fighter = world.fight.fighters[index];
    fighter = {};
    fighter.in = 1;
    fighter.computer = computer;
    // the first place nobody starts at
    for (int i = 0; i < max_players; ++i) {
        const Fighter& other = world.fight.fighters[i];
        if (i != index && other.in && other.place == fighter.place) {
            fighter.place += 1;
            i = -1;
        }
    }
    if (computer) {
        dress_computer(world, index);
        new_brain(world, index);
    }
}

// who has come and gone. The computer plays on for whoever goes; whoever comes takes one over
static void keep_fighters(World& world, const Stage& stage) {
    Fight& fight = world.fight;
    for (int i = 0; i < max_players; ++i) {
        Fighter& fighter = fight.fighters[i];
        const bool here = plays(world.players[i]);
        if (here && fighter.in) {
            fighter.computer = 0;
        } else if (here) {
            enter_fighter(world, i, false);
            hide_fighter(world, stage, i);
            const bool sudden = fight.phase == FightPhase::sudden || fight.phase == FightPhase::sudden_countdown;
            const bool dropped = fight.phase == FightPhase::countdown && fight.steps >= fight_drop_steps;
            if (sudden) {
                fighter.state = FighterState::out;
            } else if (fight.phase == FightPhase::play || dropped) {
                revive_fighter(world, stage, i);
            }
            fight.rank_again = 1;
        } else if (fighter.in && !fighter.computer) {
            const bool stays = world.fight_rules.fill > 0;
            if (stays) {
                fighter.computer = 1;
                dress_computer(world, i);
                new_brain(world, i);
                hide_fighter(world, stage, i);
                fighter.state = FighterState::out;
                if (fight.phase == FightPhase::play) {
                    revive_fighter(world, stage, i);
                }
            } else {
                fighter = {};
            }
            fight.rank_again = 1;
        }
    }
}

// the computer makes up the numbers. decomp: fight_init
static void fill_up(World& world) {
    Fight& fight = world.fight;
    int people = 0;
    for (int i = 0; i < max_players; ++i) {
        Fighter& fighter = fight.fighters[i];
        people += plays(world.players[i]);
        if (plays(world.players[i]) && !fighter.in) {
            enter_fighter(world, i, false);
        } else if (!plays(world.players[i]) && fighter.in && !fighter.computer) {
            fighter = {};
        }
    }
    const int alone = people <= 1 ? 4 : 0;
    const int want = std::max(fight_fill(world.fight_rules), alone);
    for (int i = 0; i < max_players && fighter_count(world) < want; ++i) {
        if (!fight.fighters[i].in) {
            enter_fighter(world, i, true);
        }
    }
    for (int i = max_players - 1; i >= 0 && fighter_count(world) > std::max(want, people); --i) {
        if (fight.fighters[i].computer) {
            fight.fighters[i] = {};
        }
    }
    int place = 0;
    for (Fighter& fighter : fight.fighters) {
        if (fighter.in) {
            fighter.place = static_cast<std::uint8_t>(place++);
        }
    }
}

// decomp: fight_round_init
static void start_round(World& world, const Stage& stage) {
    Fight& fight = world.fight;
    world.started_game = world.game = fight.game;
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
    world.jamabars = {};
    reset_groups(world, stage);
    step_groups(world, stage);

    fill_up(world);
    fight.boxes = {};
    fight.items = {};
    fight.drop = 0;
    // decomp2: game 2's round is always a minute (event_info_init)
    fight.clock_start = fight.clock = fight.game == Game::two ? 3600 : fight_seconds(world.fight_rules) * 60;
    for (int i = 0; i < max_players; ++i) {
        Fighter& fighter = fight.fighters[i];
        if (!fighter.in) {
            continue;
        }
        // decomp: fight_hud_show_results adds up every round's points
        fighter.total = static_cast<std::uint16_t>(std::min(fighter.total + std::max(fighter.score, 0), 9999));
        fighter.score = 0;
        fighter.survivor = 0;
        fighter.invincible = 0;
        fighter.credit = {};
        fighter.glove = {};
        fighter.glove.aim = {0, 0, 1};
        fighter.glove.steps = 10;
        fighter.hit_stop = 0;
        fighter.punched = 0;
        hide_fighter(world, stage, i);
        reset_glove(world, i);
        if (fight.game == Game::two) {
            set_glove_kind(world, i);
        }
    }
    // decomp2: matchStages, fight_stage_set: the jungle drops boxes, the next has walls, the last panels
    static constexpr RingSetup setups[fight_stages] = {RingSetup::boxes, RingSetup::walls, RingSetup::panels};
    fight.ring = {};
    if (fight.game == Game::two) {
        start_ring(world, stage, setups[fight.stage % fight_stages]);
    }
    rank_fighters(world);
    set_fight_camera(world, FightCameraState::circle);
    go_to(fight, FightPhase::intro);
    say(world, FightCue::intro);
}

static void next_round(World& world) {
    Fight& fight = world.fight;
    fight.round += 1;
    const int stage = world.fight_rules.stage;
    fight.stage = static_cast<std::uint8_t>(stage > 0 ? stage - 1 : (fight.round - 1) % fight_stages);
    world.started_stage = 0;
}

static bool anyone_pressed_a(const World& world) {
    for (int i = 0; i < max_players; ++i) {
        if (pressed_a(world, i)) {
            return true;
        }
    }
    return false;
}

// decomp: fight_intro
static void step_intro(World& world) {
    Fight& fight = world.fight;
    const bool skip = fight.steps > 30 && anyone_pressed_a(world);
    if (fight.steps == round_voice_step) {
        say(world, FightCue::round);
    }
    if (fight.steps >= intro_steps || skip) {
        go_to(fight, FightPhase::countdown);
        set_fight_camera(world, FightCameraState::fly_in);
        rank_fighters(world);
        say(world, FightCue::count, 3);
    }
}

static void begin(World& world, FightPhase phase) {
    go_to(world.fight, phase);
    say(world, FightCue::fight);
    for (int i = 0; i < max_players; ++i) {
        if (world.fight.fighters[i].in && phase == FightPhase::play) {
            add_fight_cue(world, FightCue::yell, i, world.balls[i].pos);
        }
    }
}

// decomp: fight_count_down
static void step_countdown(World& world, const Stage& stage) {
    Fight& fight = world.fight;
    if (fight.steps == 60 || fight.steps == 120) {
        say(world, FightCue::count, 3 - fight.steps / 60);
    }
    if (fight.steps == fight_drop_steps) {
        for (int i = 0; i < max_players; ++i) {
            if (fight.fighters[i].in) {
                drop_fighter(world, stage, i);
            }
        }
    }
    if (fight.steps >= fight_countdown_steps) {
        begin(world, FightPhase::play);
    }
}

// out of the ring, and back. decomp: fight_play, fight_sudden_death_play
static void step_falls(World& world, const Stage& stage, int index) {
    Fight& fight = world.fight;
    Fighter& fighter = fight.fighters[index];
    const Ball& ball = world.balls[index];
    if (fighter.state == FighterState::play) {
        if (fell_out(world, stage, ball) || length(ball.pos) > 2 * 31.25f) {
            fighter.state = FighterState::falling;
            fighter.state_steps = 0;
            fighter.invincible = 0;
            score_fall(world, index);
            add_fight_cue(world, FightCue::fall, index, ball.pos);
        }
    } else if (fighter.state == FighterState::falling && fighter.state_steps > 30) {
        clear_glove(fighter);
        if (fight.phase == FightPhase::sudden) {
            fighter.state = FighterState::out;
            fighter.fell_at = ball.pos;
            world.balls[index].state = BallState::waiting;
            add_fight_cue(world, FightCue::knocked_out, index, ball.pos);
        } else {
            revive_fighter(world, stage, index);
        }
    } else if (fighter.state == FighterState::hover) {
        const bool now = fighter.computer ? fighter.state_steps > 60 : pressed_a(world, index);
        if (now || fighter.state_steps > 180) {
            fighter.state = FighterState::play;
            fighter.state_steps = 0;
            fighter.invincible = 120;
            world.balls[index].vel.y += 0.15f;
            world.balls[index].steps = 0;
            add_fight_cue(world, FightCue::respawn, index, ball.pos);
        }
    }
    if (ball.on_ground) {
        for (std::uint8_t& steps : fighter.credit) {
            steps -= steps > 0;
        }
    }
    fighter.bump_wait -= fighter.bump_wait > 0;
}

static void keep_ranks(World& world) {
    if (world.fight.rank_again) {
        rank_fighters(world);
        world.fight.rank_again = 0;
    }
}

// the winners rise, the others sulk. decomp: fight_round_end_init, fight_give_ko_points
static void end_round(World& world, const Stage& stage) {
    Fight& fight = world.fight;
    rank_fighters(world);
    for (int i = 0; i < max_players; ++i) {
        Fighter& fighter = fight.fighters[i];
        if (!fighter.in) {
            continue;
        }
        Ball& ball = world.balls[i];
        world.players[i].phase = PlayerPhase::waiting;
        world.players[i].tilt_x = world.players[i].tilt_z = 0;
        fighter.invincible = 0;
        const bool away = ball.pos.y < stage.fall_out_y || fighter.state == FighterState::hidden ||
                          fighter.state == FighterState::revive || fighter.state == FighterState::out;
        if (fighter.rank == 0) {
            if (away) {
                ball.pos = ball.prev_pos = fight_start(stage, fighter.place);
                ball.vel = {};
            }
            fighter.state = FighterState::play;
            ball.state = BallState::goal;
            ball.state_steps = 0;
            fighter.wins = static_cast<std::uint8_t>(std::min(fighter.wins + 1, 99));
            fight.over |= fighter.wins >= world.fight_rules.wins;
        } else if (!away) {
            fighter.state = FighterState::play;
        }
    }
    breed_brains(world);
    go_to(fight, FightPhase::round_end);
    set_fight_camera(world, FightCameraState::winner);
}

static int match_point_leaders(const World& world) {
    int count = 0;
    for (const Fighter& fighter : world.fight.fighters) {
        count += fighter.in && fighter.rank == 0 && fighter.wins + 1 >= world.fight_rules.wins;
    }
    return count;
}

// only the leaders a round from winning fight on. decomp: fight_sudden_death_init
static void start_sudden_death(World& world, const Stage& stage) {
    Fight& fight = world.fight;
    go_to(fight, FightPhase::sudden_countdown);
    set_fight_camera(world, FightCameraState::fly_in);
    say(world, FightCue::sudden);
    for (int i = 0; i < max_players; ++i) {
        Fighter& fighter = fight.fighters[i];
        if (!fighter.in) {
            continue;
        }
        fighter.invincible = 0;
        clear_glove(fighter);
        // decomp2: fight_sudden_death_init: every leader fights on, the others are out
        const bool on = fight.game == Game::two ? fighter.rank == 0 : fighter.wins + 1 >= world.fight_rules.wins;
        if (fighter.rank == 0 && on) {
            revive_fighter(world, stage, i);
        } else {
            fighter.fell_at = world.balls[i].pos;
            fighter.state = FighterState::out;
            world.balls[i].state = BallState::waiting;
            reset_glove(world, i);
            if (fight.game != Game::two) {
                add_fight_cue(world, FightCue::star, i, fighter.fell_at);
            }
        }
    }
    if (fight.game == Game::two) {
        start_ring(world, stage, RingSetup::falling); // the floor comes apart
    }
}

// decomp: fight_sudden_death_play: the survivor is the one left, or, if the last go out on one step,
// the last of them in order who was still in as that step began
static void step_sudden_death(World& world, const Stage& stage) {
    Fight& fight = world.fight;
    int left = 0;
    int last = -1;
    int survivor = 0;
    for (int i = 0; i < max_players; ++i) {
        if (fight.fighters[i].in) {
            if (fight.fighters[i].state != FighterState::out) {
                survivor = i;
            }
            step_falls(world, stage, i);
            if (fight.fighters[i].state != FighterState::out) {
                left += 1;
                last = i;
            }
        }
    }
    keep_ranks(world);
    if (left <= 1) {
        fight.fighters[left == 1 ? last : survivor].survivor = 1;
        end_round(world, stage);
    }
}

// decomp: fight_round_end
static void step_round_end(World& world) {
    Fight& fight = world.fight;
    const int bell = fight.steps - first_bell;
    if (bell >= 0 && bell % bell_every == 0 && bell <= fight_bells * bell_every) {
        say(world, FightCue::bell);
    }
    if (fight.steps == over_step) {
        say(world, FightCue::over);
    }
    if (fight.steps == cheer_step) {
        for (int i = 0; i < max_players; ++i) {
            if (fight.fighters[i].in && fight.fighters[i].rank == 0) {
                add_fight_cue(world, FightCue::cheer, i, world.balls[i].pos);
            }
        }
    }
    const bool skip = fight.steps > 300 && fight.steps < round_end_steps - 60 && anyone_pressed_a(world);
    if (skip) {
        fight.steps = round_end_steps - 60;
    }
    if (fight.steps > round_end_steps) {
        if (fight.over && fight.game == Game::two) {
            // game 2 has no results board: the match's end goes straight to the prize-giving and its
            // song (hyosho). decomp2: fight_next_round, fight_results_init
            go_to(fight, FightPhase::results);
            if (!start_party_commend(world)) {
                go_to_menu(world);
            }
        } else if (fight.over) {
            // game 1's RESULT board is over the prize-giving, both at once. decomp: fight_results_init
            go_to(fight, FightPhase::results);
            say(world, FightCue::results);
            start_party_commend(world);
        } else {
            next_round(world);
        }
    }
}

static void step_phase(World& world, const Stage& stage) {
    Fight& fight = world.fight;
    fight.steps += 1;
    switch (fight.phase) {
    case FightPhase::intro:
        step_intro(world);
        break;
    case FightPhase::countdown:
        step_countdown(world, stage);
        break;
    case FightPhase::play:
        for (int i = 0; i < max_players; ++i) {
            if (fight.fighters[i].in) {
                step_falls(world, stage, i);
            }
        }
        keep_ranks(world);
        fight.clock -= 1;
        if (fight.clock <= 0) {
            fight.clock = 0;
            const bool tie = fight.game == Game::two ? fight.leaders > 1 : match_point_leaders(world) > 1;
            if (tie) {
                start_sudden_death(world, stage);
            } else {
                end_round(world, stage);
            }
        }
        break;
    case FightPhase::sudden_countdown:
        if (fight.steps >= sudden_steps) {
            begin(world, FightPhase::sudden);
        }
        break;
    case FightPhase::sudden:
        step_sudden_death(world, stage);
        break;
    case FightPhase::round_end:
        step_round_end(world);
        break;
    case FightPhase::results:
        if (step_party_commend(world)) {
            break;
        }
        if (fight.steps > results_steps || (fight.steps > 120 && anyone_pressed_a(world))) {
            if (!start_party_commend(world)) {
                go_to_menu(world);
            }
        }
        break;
    }
}

// the stick tilts the ring only while they fight
static void lean(World& world, const Stage& stage, int index) {
    const Fight& fight = world.fight;
    Player& player = world.players[index];
    const bool fights = (fight.phase == FightPhase::play || fight.phase == FightPhase::sudden) &&
                        fight.fighters[index].state == FighterState::play;
    player.phase = fights ? PlayerPhase::play : PlayerPhase::waiting;
    if (!fights) {
        player.tilt_x = player.tilt_z = 0;
    } else if (fight.fighters[index].computer) {
        player.tilt_x = to_angle(player.input.stick_y / -60.0f * degrees(34.5f));
        player.tilt_z = to_angle(player.input.stick_x / -60.0f * degrees(34.5f));
    } else {
        step_tilt(world, stage, index);
    }
}

void step_fight(World& world, GameData& data) {
    Fight& fight = world.fight;
    if (fight.round == 0) {
        next_round(world);
    }
    const Stage* found = find_stage(data, fight.game, first_fight_stage + fight.stage);
    if (!found) {
        return;
    }
    const Stage& stage = *found;
    if (world.started_stage != stage.id) {
        start_round(world, stage);
    } else {
        keep_fighters(world, stage);
        step_phase(world, stage);
        if (world.screen != Screen::fight || world.started_stage == 0) {
            return; // the next step starts it
        }
    }
    for (int i = 0; i < max_players; ++i) {
        if (fight.fighters[i].in && fight.fighters[i].computer) {
            think(world, stage, i);
        }
    }
    collide_boxes(world);
    collide_fighters(world);
    drop_boxes(world, stage);
    step_groups(world, stage);
    if (fight.game == Game::two) {
        step_ring(world, stage);
    }
    for (int i = 0; i < max_players; ++i) {
        if (fight.fighters[i].in) {
            lean(world, stage, i);
            step_fighter(world, stage, i);
        }
    }
    for (int i = 0; i < max_players; ++i) {
        if (fight.fighters[i].in) {
            if (fight.game == Game::two) {
                step_glove2(world, stage, i);
            } else {
                step_glove(world, stage, i);
            }
            punch_boxes(world, stage, i);
        }
    }
    step_boxes(world, stage);
    step_things(world, stage);
    for (int i = 0; i < max_players; ++i) {
        if (fight.fighters[i].in) {
            if (fight.game == Game::two) {
                hit_with_glove2(world, i);
            } else {
                hit_with_glove(world, i);
            }
            push_boxes(world, i);
        }
    }
    step_fight_items(world, stage);
    step_fight_camera(world, stage);
    for (int i = 0; i < max_players; ++i) {
        if (fight.fighters[i].in && world.balls[i].state != BallState::waiting) {
            step_monkey(world, stage, world.balls[i]);
        }
    }
}
