// Monkey Soccer's match: setting it up, the game states frame by frame (kickoff, play, the restart
// after a goal, half time, the end), the clock, and the sounds the play makes.
// decomp2: mini_futsal.c (futsal_init, futsal_main and the states' init and main functions)
#include "world/soccer.hpp"
#include "math/trig.hpp"
#include "stage/game_data.hpp"
#include "world/soccer_play.hpp"
#include "world/step.hpp"
#include "world/world.hpp"

#include <cstring>

// the monkeys of a team by its character, man by man. decomp2: futsal_load_apes
static constexpr std::int8_t team_charas[4][soccer_side] = {
    {2, 1, 0, 3, 1},
    {2, 2, 1, 0, 3},
    {0, 1, 3, 3, 2},
    {3, 1, 0, 2, 0},
};

int chara_of(const Soccer& soccer, const SoccerMan& man) {
    const int chara = soccer.match.chara[man.team % 2] & 3;
    return team_charas[chara][man.index % soccer_side];
}

int soccer_rand(World& world) {
    world.random.state = world.random.state * 0x41C64E6Du + 0x3039u;
    return static_cast<int>((world.random.state >> 16) & 0x7FFF);
}

float soccer_rand_float(World& world) {
    return static_cast<float>(soccer_rand(world)) / 32767.0f;
}

void add_soccer_cue(World& world, SoccerCue cue, int player, Vec3 pos, int sound) {
    add_cue(world, CueKind::soccer, player, static_cast<int>(cue) | sound << 6, pos);
}

// decomp2: futsal_init's futsalMatch.timeLimit (minutes * 3600 / 2 frames)
int soccer_half_seconds(const SoccerRules& rules) {
    static constexpr int minutes[soccer_times] = {2, 3, 5, 10, 20};
    return 30 * minutes[rules.time % soccer_times];
}

// frames between two of the computer's decisions. decomp2: futsal_init's futsalSettings[5]
int soccer_think_time(const SoccerRules& rules) {
    static constexpr int times[soccer_levels] = {0x7F, 0x40, 0x20, 0x10, 8, 1};
    return times[rules.level % soccer_levels];
}

// each team's monkeys and the formation that comes with them. decomp2: futsal_init's switch
void soccer_charas(Soccer& soccer, const SoccerRules& rules) {
    static constexpr std::int8_t formations[4] = {1, 2, 0, 1};
    for (int team = 0; team < 2; ++team) {
        const int chara = rules.chara[team] & 3;
        soccer.match.chara[team] = static_cast<std::int8_t>(chara);
        soccer.match.formation[team] = formations[chara];
    }
    if (soccer.state.mode == 1) { // the tournament's first rival
        soccer.match.chara[1] = 3;
        soccer.match.formation[1] = 1;
    }
}

// --- sounds. decomp2: futsal_sound_* and the sound queues ---

void play_sound(World& world, SoccerCue cue, int sound) {
    add_soccer_cue(world, cue, 0, soccer_ball_pos(world.soccer), sound);
}

// decomp2: futsal_delay_sound
static void delay_sound(Soccer& soccer, std::uint8_t flags, int time, int sound) {
    for (SoccerDelayedSound& delayed : soccer.delayed) {
        if (delayed.flags & 1) {
            delayed = {flags, 0, static_cast<std::int16_t>(time), static_cast<std::int16_t>(sound), {0, 0}};
            return;
        }
    }
}

// the commentator's next line, `delay` frames on. decomp2: futsal_queue_sound (the pitch is left out)
void queue_sound(Soccer& soccer, int sound, int delay) {
    SoccerSoundQueue& queue = soccer.queue;
    queue.sound[queue.tail] = static_cast<std::int16_t>(sound);
    queue.time[queue.tail] = soccer.match.frame + delay;
    queue.tail = static_cast<std::int8_t>((queue.tail + 1) % 16);
    if (queue.tail == queue.head) {
        queue.tail = static_cast<std::int8_t>((queue.tail + 15) % 16);
    }
}

void sound_pass(World& world, float volume) {
    play_sound(world, SoccerCue::pass, volume < 0.5f ? 0x253 : 0x254);
}
void sound_flick(World& world, float volume) {
    play_sound(world, SoccerCue::flick, volume < 0.5f ? 0x257 : 0x247);
}
void sound_shot(World& world, float volume) {
    play_sound(world, SoccerCue::shot, volume < 0.5f ? 0x255 : 0x256);
}
void sound_touch(World& world, float speed) {
    play_sound(world, SoccerCue::touch, speed < 0.5f ? 0x247 : speed < 0.9f ? 0x24A : 0x24B);
}
// the ball's path is known at the kick: its bounces sound then, `frame` frames on
void sound_bounce(Soccer& soccer, float volume, int frame) {
    delay_sound(soccer, 2, frame, volume > 0.5f ? 0x251 : 0x250);
}
void sound_tackle(World& world, float volume) {
    play_sound(world, SoccerCue::tackle, volume < 0.3f ? 0x259 : volume < 0.6f ? 0x24C : 0x258);
}
void sound_net(Soccer& soccer, float volume, int frame) {
    delay_sound(soccer, 2, frame, volume < 0.5f ? 0x24F : 0x24E);
}
// the whistle, and with `jingle` another sound two seconds later. decomp2: futsal_sound_end
void sound_end(World& world, bool jingle) {
    play_sound(world, SoccerCue::whistle_end, 0x25A);
    if (jingle) {
        delay_sound(world.soccer, 0, 120, 0x249);
    }
}

void clear_sounds(Soccer& soccer) {
    for (SoccerDelayedSound& delayed : soccer.delayed) {
        delayed.flags = 1;
    }
}

// a new kick drops the ball's sounds to come. decomp2: futsal_clear_ball_sounds
void clear_ball_sounds(Soccer& soccer) {
    for (SoccerDelayedSound& delayed : soccer.delayed) {
        if (delayed.flags & 2) {
            delayed.flags = 1;
        }
    }
}

// decomp2: futsal_run_sounds
static void run_sounds(World& world) {
    Soccer& soccer = world.soccer;
    for (SoccerDelayedSound& delayed : soccer.delayed) {
        if (delayed.flags & 1) {
            continue;
        }
        delayed.time -= 1;
        if (delayed.time <= 0) {
            const int sound = delayed.sound;
            const SoccerCue cue = sound == 0x249                  ? SoccerCue::end_jingle
                                  : sound == 0x24E || sound == 0x24F ? SoccerCue::net
                                                                     : SoccerCue::bounce;
            play_sound(world, cue, sound);
            delayed.flags = 1;
        }
    }
    SoccerSoundQueue& queue = soccer.queue;
    if (queue.head != queue.tail && queue.time[queue.head] <= soccer.match.frame) {
        play_sound(world, SoccerCue::commentary, queue.sound[queue.head]);
        queue.head = static_cast<std::int8_t>((queue.head + 1) % 16);
    }
}

// --- setting up ---

// both teams at their kickoff places, `team` with the ball; before the match in their lines, at a
// penalty where plan_pk put them. decomp2: futsal_place_players
void place_men(World& world, int team) {
    Soccer& soccer = world.soccer;
    const SoccerStage stage = soccer.state.state;
    const bool versus = stage == SoccerStage::versusdisp;
    for (int i = 0; i < soccer_men; ++i) {
        SoccerMan& man = soccer.men[i];
        man.active = 1;
        man.index = static_cast<std::int8_t>(i);
        man.team = static_cast<std::int8_t>(i / soccer_side);
        man.tackle = 0;
        if (stage == SoccerStage::pk_restart || stage == SoccerStage::pk) {
            man.pos.x = man.spot.x;
            man.pos.z = man.spot.z;
        } else {
            float x = 0, z = 0;
            std::uint8_t spots = man.team == team ? kickoff_spots_of(soccer, man.team) : receive_spots_of(soccer, man.team);
            if (versus) {
                spots = 36; // decomp2: futsalTitleSpots
                x = soccer_rand_float(world) * 0.5f * 0.1f - 0.025f;
                z = soccer_rand_float(world) * 0.5f * 0.1f - 0.025f;
            }
            const std::uint8_t now = soccer.state.spots[man.team];
            soccer.state.spots[man.team] = spots;
            const Vec3 spot = spot_of(soccer, man.team, i);
            soccer.state.spots[man.team] = now;
            man.pos.x = x + soccer.state.side[man.team] * spot.x;
            man.pos.z = z + spot.z;
        }
        man.pos.y = 0.5f;
        man.vel = {0, 0, 0};
        man.ball_rot = quat_unit(man.ball_rot);
        man.ball_spin = {0, 0, 0, 1};
        if (versus) {
            man.face = {-1.0f, 0.0f};
        } else {
            const float inv = inverse_root(man.pos.z * man.pos.z + man.pos.x * man.pos.x);
            man.face = {man.pos.z * inv, -man.pos.x * inv};
        }
        man.action = man.action_sub = 0;
        man.dir = face_dir(man.pos, soccer.ball.pos[soccer.ball.cur]);
        man.mark = -1;
    }
}

// random first turns of the men's balls. decomp2: futsal_spin_balls
static void spin_balls(World& world) {
    for (SoccerMan& man : world.soccer.men) {
        man.ball_rot = {soccer_rand_float(world), soccer_rand_float(world), soccer_rand_float(world),
                        soccer_rand_float(world)};
        man.ball_rot = quat_unit(man.ball_rot);
    }
}

// decomp2: futsal_reset_state
static void reset_state(Soccer& soccer) {
    SoccerState& state = soccer.state;
    state.field = SoccerField::loose;
    state.ball_player = 0;
    state.chaser = 5;
    state.attack = 0;
    state.dribble = 0;
    state.goal_timer = 0;
    state.scorer = 0;
    state.goal_team = -1;
}

// decomp2: futsal_reset_match
void reset_match(World& world) {
    Soccer& soccer = world.soccer;
    soccer.state.side = {-1.0f, 1.0f};
    soccer.match.half = 0;
    soccer.match.time = soccer.match.time_limit;
    soccer.match.score = {0, 0};
    soccer.match.kickoff = soccer.match.first_kickoff = static_cast<std::int8_t>(soccer_rand(world) % 2);
    soccer.match.tactics = {1, 1};
    soccer.match.frame = 0;
    soccer.match.radar = 0;
    soccer.match.hud = 0;
    reset_state(soccer);
}

void start_soccer(World& world) {
    std::memset(static_cast<void*>(&world.soccer), 0, sizeof world.soccer);
    world.screen = Screen::soccer;
}

// decomp2: futsal_init
static void start_match(World& world, const Stage& stage) {
    Soccer& soccer = world.soccer;
    world.started_game = world.game = Game::two;
    world.started_stage = world.stage = stage.id;
    world.phase = StagePhase::play;
    world.end = StageEnd::none;
    world.starts += 1;
    world.groups = {};
    world.balls = {};
    reset_groups(world, stage);
    step_groups(world, stage);
    std::memset(static_cast<void*>(&soccer), 0, sizeof soccer);
    const SoccerRules& rules = world.soccer_rules;
    soccer.state.mode = static_cast<std::int8_t>(rules.mode == static_cast<int>(SoccerMode::penalties) ? 2
                                                 : rules.mode == static_cast<int>(SoccerMode::tournament) ? 1
                                                                                                         : 0);
    soccer.state.round = 0;
    soccer_charas(soccer, rules);
    soccer.state.think_time = soccer.state.think_left = static_cast<std::int8_t>(soccer_think_time(rules));
    soccer.state.penalties = static_cast<std::int8_t>(rules.penalties != 0);
    soccer.match.time_limit = soccer_half_seconds(rules) * 60;
    soccer.state.speed = 1.0f;
    soccer.state.cursor = {0, 5};
    soccer.queue = {};
    clear_sounds(soccer);
    hand_out_men(world);
    reset_ball(soccer);
    soccer.state.next_state = SoccerStage::versusdisp;
    soccer.state.state = SoccerStage::none;
    reset_match(world);
    pk_reset(world);
    ball_at(soccer, {0.0f, 0.25f, 4.125f});
    spin_balls(world);
    place_men(world, soccer.match.kickoff);
}

// --- the states ---

// decomp2: futsal_kickoff_init
static void kickoff_init(World& world) {
    Soccer& soccer = world.soccer;
    clear_sounds(soccer);
    reset_state(soccer);
    reset_ball(soccer);
    place_men(world, soccer.match.kickoff);
    const SoccerMan& man = soccer.men[soccer.match.kickoff * soccer_side];
    const Vec3 to = {man.pos.x - 0.75f * soccer.state.side[man.team], 0.25f, man.pos.z};
    kick_to(world, soccer.ball.pos[soccer.ball.cur], to, 0.5f, 30, soccer_gravity);
    sound_pass(world, 1.0f);
    play_sound(world, SoccerCue::whistle_start, 0x25B);
    if (soccer.match.time == soccer.match.time_limit) {
        queue_sound(soccer, 0x369, 30);
    }
}

// counts a goal; eight frames later the replay. decomp2: futsal_check_goal
static void check_goal(World& world) {
    Soccer& soccer = world.soccer;
    SoccerState& state = soccer.state;
    if (state.goal_timer > 0) {
        state.goal_timer += 1;
        if (state.goal_timer >= 8) {
            queue_sound(soccer, soccer.match.half >= 2 ? 0x37C : 0x37B, 1);
            state.next_state = SoccerStage::replay;
        }
        return;
    }
    const float x = soccer.ball.pos[soccer.ball.cur].x;
    if (x < -16.0f) {
        state.goal_team = state.side[0] < 0 ? 1 : 0;
        state.goal_timer = 1;
    } else if (x > 16.0f) {
        state.goal_team = state.side[0] < 0 ? 0 : 1;
        state.goal_timer = 1;
    }
    if (state.goal_timer == 1) {
        soccer.match.score[state.goal_team] += 1;
        state.scorer = soccer.ball.kicker;
        add_soccer_cue(world, SoccerCue::goal, state.goal_team, soccer_ball_pos(soccer));
    }
}

// decomp2: futsal_game_main
static void game_main(World& world) {
    Soccer& soccer = world.soccer;
    read_pads(world);
    change_tactics(soccer);
    think(world);
    run_players(world);
    part_players(soccer);
    move_players(soccer);
    do_kick(world);
    move_ball(soccer);
    check_goal(world);
    if (soccer.match.time > 0) {
        soccer.match.time -= 1;
    }
    // a shot on its way to the goal is played out
    const SoccerBall& ball = soccer.ball;
    if (soccer.match.time != 0 ||
        !(ball.goal == 0 || ball.goal_frame + 60 < ball.cur || ball.cur >= soccer_ball_path - 1)) {
        return;
    }
    if (soccer.match.half == 0) {
        soccer.state.next_state = SoccerStage::halftime;
        sound_end(world, true);
        add_soccer_cue(world, SoccerCue::half_time, 0, soccer_ball_pos(soccer));
    } else if (soccer.match.score[0] == soccer.match.score[1]) {
        // a draw: penalties, or another half
        if (soccer.state.penalties) {
            soccer.state.next_state = SoccerStage::pk_coin;
        } else {
            soccer.state.next_state = SoccerStage::halftime;
            play_sound(world, SoccerCue::commentary, 0x3BC);
            add_soccer_cue(world, SoccerCue::half_time, 0, soccer_ball_pos(soccer));
        }
        sound_end(world, false);
    } else {
        soccer.state.next_state = SoccerStage::gameover;
        sound_end(world, false);
    }
}

// everybody to his place and the ball to the middle, five seconds at most
// decomp2: futsal_restart_main, futsal_halftime_main (no skid marks to mend)
static void restart_main(World& world, int most) {
    Soccer& soccer = world.soccer;
    read_pads(world);
    change_tactics(soccer);
    plan_restart(world);
    run_players(world);
    if (soccer.state.state == SoccerStage::halftime) {
        for (SoccerMan& man : soccer.men) {
            man.dir = face_dir(man.pos, soccer.ball.pos[soccer.ball.cur]);
        }
    }
    part_players(soccer);
    move_players(soccer);
    do_kick(world);
    move_ball(soccer);
    const Vec3 ball = soccer.ball.pos[soccer.ball.cur];
    if (!(ball.x * ball.x + (ball.y - 0.25f) * (ball.y - 0.25f) + ball.z * ball.z < 0.001f || soccer.state.timer > most)) {
        return;
    }
    for (const SoccerMan& man : soccer.men) {
        if (man.move != SoccerMove::stop && soccer.state.timer <= most) {
            return;
        }
    }
    if (soccer.state.state == SoccerStage::halftime) {
        soccer.match.time = soccer.match.time_limit;
        soccer.match.half += 1;
    }
    soccer.state.next_state = SoccerStage::kickoff;
}

// decomp2: futsal_halftime_init
static void halftime_init(World& world) {
    Soccer& soccer = world.soccer;
    soccer.match.kickoff = static_cast<std::int8_t>(soccer.match.half & 1 ? soccer.match.first_kickoff
                                                                          : 1 - soccer.match.first_kickoff);
    soccer.state.side[0] = -soccer.state.side[0];
    soccer.state.side[1] = -soccer.state.side[1];
    do_kick(world);
    if (soccer.match.half == 0) {
        queue_sound(soccer, 0x36D, 30);
    }
}

static void init_state(World& world) {
    Soccer& soccer = world.soccer;
    switch (soccer.state.state) {
    case SoccerStage::versusdisp:
        versus_init(world);
        break;
    case SoccerStage::kickoff:
        kickoff_init(world);
        break;
    case SoccerStage::replay:
        replay_init(world);
        break;
    case SoccerStage::perform:
        perform_init(world);
        break;
    case SoccerStage::restart:
        do_kick(world);
        break;
    case SoccerStage::halftime:
        halftime_init(world);
        break;
    case SoccerStage::pk_coin:
        pk_coin_init(world);
        break;
    case SoccerStage::pk:
        pk_init(world);
        break;
    case SoccerStage::gameover:
        gameover_init(world);
        break;
    default:
        break;
    }
    soccer.state.skip = 0;
}

static void run_state(World& world) {
    Soccer& soccer = world.soccer;
    SoccerState& state = soccer.state;
    switch (state.state) {
    case SoccerStage::versusdisp:
        versus_main(world);
        break;
    case SoccerStage::kickoff:
        read_pads(world);
        change_tactics(soccer);
        move_ball(soccer);
        if (state.timer >= 30) {
            state.next_state = SoccerStage::game;
        }
        break;
    case SoccerStage::game:
        game_main(world);
        break;
    case SoccerStage::replay:
        replay_main(world);
        break;
    case SoccerStage::perform:
        perform_main(world);
        break;
    case SoccerStage::restart:
        restart_main(world, 300);
        break;
    case SoccerStage::halftime:
        restart_main(world, 600);
        break;
    case SoccerStage::pk_coin:
        pk_coin_main(world);
        break;
    case SoccerStage::pk_restart:
        pk_restart_main(world);
        break;
    case SoccerStage::pk:
        pk_main(world);
        break;
    case SoccerStage::gameover:
        gameover_main(world);
        break;
    case SoccerStage::ver_restart:
        ver_restart_main(world);
        break;
    case SoccerStage::commend:
        commend_main(world);
        break;
    default: // the debug states
        state.next_state = SoccerStage::gameover;
        break;
    }
    // the tactics' sprites go, and leave them -1. decomp2: futsal_tactics_mark_main
    const bool ended = state.state == SoccerStage::gameover || state.state == SoccerStage::pk ||
                       state.state == SoccerStage::pk_coin || state.state == SoccerStage::pk_restart;
    if (ended && state.mode != 2) {
        soccer.match.tactics = {-1, -1};
    }
}

// decomp2: futsal_main
static void soccer_main(World& world, const SoccerMotions& motions) {
    Soccer& soccer = world.soccer;
    soccer.match.frame += 1;
    start_frame(soccer);
    if (soccer.state.next_state != soccer.state.state) {
        soccer.state.state = soccer.state.next_state;
        soccer.state.timer = 0;
        init_state(world);
    }
    run_state(world);
    if (world.screen != Screen::soccer) {
        return;
    }
    run_motions(soccer, motions);
    run_sounds(world);
    soccer.state.timer += 1;
}

// someone came or went: the teams are picked again, the play goes on
static void keep_people(World& world) {
    const Soccer& soccer = world.soccer;
    for (int p = 0; p < max_players; ++p) {
        if ((soccer.man_of[p] >= 0) != plays(world.players[p])) {
            hand_out_men(world);
            return;
        }
    }
}

// TODO: the original's cameras (futsal_camera_*); for now along the side, following the ball
static void step_soccer_camera(World& world, int player) {
    const Soccer& soccer = world.soccer;
    PlayCamera& camera = world.players[player].camera;
    const int man = soccer.man_of[player];
    const Vec3 ball = soccer_ball_pos(soccer);
    const Vec3 follow = man >= 0 ? (soccer.men[man].pos + ball) * 0.5f : ball;
    const Vec3 at = {follow.x < -8 ? -8 : follow.x > 8 ? 8 : follow.x, 0, follow.z * 0.5f};
    const Vec3 eye = {at.x, 9, at.z + 12};
    const Vec3 prev = camera.eye;
    if (camera.state != CameraState::play) {
        camera.state = CameraState::play;
        camera.eye = eye;
        camera.look_at = at;
    }
    camera.eye = camera.eye + (eye - camera.eye) * 0.1f;
    camera.look_at = camera.look_at + (at - camera.look_at) * 0.1f;
    const Vec3 way = camera.look_at - camera.eye;
    camera.rot.y = static_cast<Angle>(arc_tangent(way.x, way.z) - 0x8000);
    camera.rot.x = arc_tangent(way.y, square_root(sum_of_squares(way.x, way.z)));
    camera.rot.z = 0;
    camera.eye_vel = camera.eye - prev;
}

void step_soccer(World& world, GameData& data) {
    const Stage* found = find_stage(data, Game::two, soccer_stage);
    if (!found) {
        return;
    }
    const Stage& stage = *found;
    if (world.started_stage != stage.id || world.started_game != Game::two) {
        start_match(world, stage);
    } else {
        keep_people(world);
    }
    soccer_main(world, soccer_motions(data.soccer, data.discs[static_cast<int>(Game::two)]));
    if (world.screen != Screen::soccer) {
        return;
    }
    world.stage_time += 1;
    step_groups(world, stage);
    show_men(world, stage);
    for (int i = 0; i < max_players; ++i) {
        step_soccer_camera(world, i);
    }
}

static bool in_range(int value, int low, int high) {
    return value >= low && value <= high;
}

static bool stage_is_sound(SoccerStage stage) {
    return static_cast<int>(stage) < soccer_stages || stage == SoccerStage::none;
}

bool soccer_is_sound(const World& world) {
    const Soccer& soccer = world.soccer;
    const SoccerMatch& match = soccer.match;
    const SoccerState& state = soccer.state;
    const SoccerBall& ball = soccer.ball;
    const int last = soccer_men - 1;
    bool sound = in_range(match.kickoff, 0, 1) && in_range(match.first_kickoff, 0, 1) &&
                 stage_is_sound(state.state) && stage_is_sound(state.next_state) &&
                 static_cast<int>(state.field) < soccer_fields && in_range(state.ball_player, 0, last) &&
                 in_range(state.chaser, 0, last) && in_range(state.cursor[0], 0, last) &&
                 in_range(state.cursor[1], 0, last) && in_range(state.attack, 0, 1) &&
                 in_range(state.receiver, 0, last) && in_range(state.passer, 0, last) &&
                 in_range(state.goal_team, -1, 1) && in_range(state.scorer, -1, last) &&
                 state.spots[0] < soccer_spot_sets && state.spots[1] < soccer_spot_sets &&
                 in_range(ball.cur, 0, soccer_ball_path - 1) && in_range(ball.prev, 0, soccer_ball_path - 1) &&
                 in_range(ball.goal_frame, 0, soccer_ball_path - 1) && in_range(ball.kicker, 0, last) &&
                 in_range(soccer.kick.player, 0, last) && in_range(soccer.kick.target, 0, last) &&
                 in_range(soccer.queue.head, 0, 15) && in_range(soccer.queue.tail, 0, 15) &&
                 in_range(state.mode, 0, 2) && in_range(state.round, 0, 3) && in_range(state.star, 0, last) &&
                 in_range(state.kick_man[0], 0, last) && in_range(state.kick_man[1], 0, last) &&
                 in_range(state.replay_angle, 0, 12) && in_range(state.perform_angle, 0, 12) &&
                 in_range(match.pose, 0, 4) && in_range(soccer.play.team, 0, 1) && in_range(soccer.play.phase, 0, 4) &&
                 soccer.play.cpu_aim <= 2 && in_range(soccer.play.coin.state, 0, 2) &&
                 world.soccer_rules.time < soccer_times && world.soccer_rules.level < soccer_levels &&
                 world.soccer_rules.mode < soccer_modes && world.soccer_rules.chara[0] <= 3 &&
                 world.soccer_rules.chara[1] <= 3;
    for (int team = 0; team < 2; ++team) {
        sound = sound && in_range(match.tactics[team], -1, 2) && in_range(match.chara[team], 0, 3) &&
                in_range(match.formation[team], 0, 2);
    }
    for (int i = 0; i < soccer_men; ++i) {
        const SoccerMan& man = soccer.men[i];
        sound = sound && in_range(man.index, 0, last) && in_range(man.team, 0, 1) && static_cast<int>(man.role) < soccer_roles &&
                static_cast<int>(man.move) < soccer_moves && in_range(man.action, -1, 7) &&
                in_range(man.person, -1, max_players - 1) && in_range(man.mark, -1, 15);
    }
    for (int p = 0; p < max_players; ++p) {
        sound = sound && in_range(soccer.man_of[p], -1, last) && soccer.team_of[p] <= 1;
    }
    return sound;
}
