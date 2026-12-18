// Who is in the party, who leads it, and what they set. Commands come from other people's machines:
// whatever is in one must do no harm.
#include "formats/motion.hpp"
#include "stage/ending_data.hpp"
#include "world/course.hpp"
#include "world/options.hpp"
#include "world/race_courses.hpp"
#include "world/course2.hpp"
#include "world/step.hpp"
#include "world/story_seed.hpp"
#include "world/theatre.hpp"

#include <algorithm>

static void join(World& world, int index, const Command& command) {
    Player& player = world.players[index];
    if (player.here) {
        return;
    }
    player = {};
    player.here = 1;
    player.monkey = command.what % 4;
    player.glove = 1;
    player.fall_out = FallOut::original;
    // a ball colour someone here has goes on to the next free one: two machines' seats all start at
    // the same few. Changed later on purpose, a colour may be shared
    int colour = (static_cast<std::uint16_t>(command.value) & 0xFF) % 10; // above it, the role
    const auto taken = [&](int c) {
        for (int i = 0; i < max_players; ++i) {
            if (i != index && world.players[i].here && world.players[i].ball_colour == c) {
                return true;
            }
        }
        return false;
    };
    for (int tries = 0; tries < 10 && taken(colour); ++tries) {
        colour = (colour + 1) % 10;
    }
    player.ball_colour = static_cast<std::uint8_t>(colour);
    if (!world.players[world.leader].here) {
        world.leader = static_cast<std::uint8_t>(index);
    }
}

void leave_world(World& world, int index) {
    world.players[index] = {};
    world.target.fliers[index] = {};
    world.bowling.bowlers[index] = {};
    world.rush.players[index] = {};
    // in a race the computer takes the ball over
    for (Ball& ball : world.balls) {
        if (world.screen != Screen::race && ball.used && ball.player == index) {
            ball = {};
        }
    }
    if (world.leader != index) {
        return;
    }
    // the next in line leads
    for (int i = 0; i < max_players; ++i) {
        if (world.players[i].here) {
            world.leader = static_cast<std::uint8_t>(i);
            return;
        }
    }
    world.leader = 0;
}

static void lead_command(World& world, const Command& command) {
    switch (command.kind) {
    case CommandKind::lead:
        if (command.what < max_players && world.players[command.what].here) {
            world.leader = command.what;
        }
        break;
    case CommandKind::rule:
        change_option(world, static_cast<Option>(command.what), command.value);
        break;
    case CommandKind::pick:
        if (world.screen == Screen::menu) {
            pick_item(world, command.what, command.value != 0);
        }
        break;
    case CommandKind::skip_stage:
        skip_stage(world);
        break;
    case CommandKind::to_menu:
        if (world.screen != Screen::menu) {
            go_to_menu(world);
            if (command.value == 1) {
                open_menu(world, MenuPage::first, 0); // Exit game: the main menu, not the game's own pages
            }
        }
        break;
    case CommandKind::scene_done:
        end_story_scene(world, command.what);
        break;
    case CommandKind::reached:
        take_reached(world, command.what, command.value);
        break;
    case CommandKind::cutscenes:
        world.cutscenes_off = command.what != 0;
        break;
    case CommandKind::theatre:
        watch_in_theatre(world, command.what);
        break;
    case CommandKind::story:
        take_story_place(world, command.what, command.value);
        break;
    case CommandKind::play_stage:
        if (world.screen == Screen::menu) {
            play_stage(world, static_cast<Course>(command.what), command.value);
        }
        break;
    case CommandKind::kick:
        // the host's network drops their machine when it sees this
        if (command.what < max_players && command.what != world.leader && world.players[command.what].here) {
            add_cue(world, CueKind::kick, command.what, command.value != 0, {});
        }
        break;
    default:
        break;
    }
}

void step_commands(World& world, const Inputs& inputs) {
    for (int i = 0; i < max_players; ++i) {
        const Command& command = inputs.commands[i];
        Player& player = world.players[i];
        switch (command.kind) {
        case CommandKind::none:
            break;
        case CommandKind::nudge:
            nudge_leader(world, i);
            break;
        case CommandKind::join:
            if (is_invader(world, i)) {
                send_bot_home(world); // a bot's place, wanted by a real player
            }
            if ((static_cast<std::uint16_t>(command.value) >> 8) == join_invader) {
                invade_world(world, i, command.what, static_cast<std::uint16_t>(command.value) & 0xFF);
            } else {
                join(world, i, command);
            }
            break;
        case CommandKind::leave:
            leave_world(world, i);
            break;
        case CommandKind::monkey:
            player.monkey = command.what % 4;
            player.ball_colour = static_cast<std::uint8_t>(command.value) % 10;
            break;
        case CommandKind::loadout:
            player.glove = command.what != 0;
            break;
        case CommandKind::watch:
            watch_command(world, i, command.what != 0);
            break;
        case CommandKind::record:
            if (player.record == record_asked && command.what >= record_none && command.what <= record_most) {
                player.record = command.what;
                world.roll.players[i].seen = (command.value & 1) != 0; // its machine has seen the staff roll
            }
            break;
        case CommandKind::fall_out:
            if (command.what <= static_cast<std::uint8_t>(FallOut::instant)) {
                player.fall_out = static_cast<FallOut>(command.what);
            }
            break;
        case CommandKind::lead:
        case CommandKind::reached:
        case CommandKind::kick:
        case CommandKind::rule:
        case CommandKind::pick:
        case CommandKind::to_menu:
        case CommandKind::skip_stage:
        case CommandKind::scene_done:
        case CommandKind::cutscenes:
        case CommandKind::theatre:
        case CommandKind::story:
        case CommandKind::play_stage:
            if (i == world.leader && player.here) {
                lead_command(world, command);
            }
            break;
        }
    }
}

// a number, and not an absurd one: NaN and the infinities fail both sides
static bool fair(float x) {
    return x > -1e7f && x < 1e7f;
}

static bool fair(Vec3 v) {
    return fair(v.x) && fair(v.y) && fair(v.z);
}

static bool fair(Quat q) {
    return fair(q.x) && fair(q.y) && fair(q.z) && fair(q.w);
}

static bool fair(const Mtx& m) {
    bool sound = true;
    for (const auto& row : m.m) {
        sound = sound && fair(row[0]) && fair(row[1]) && fair(row[2]) && fair(row[3]);
    }
    return sound;
}

// a speed a step adds on: small enough that two seconds of it can't reach an unfair number
static bool slow(float x) {
    return x > -1e3f && x < 1e3f;
}

static bool slow(Vec3 v) {
    return slow(v.x) && slow(v.y) && slow(v.z);
}

// game 1's ending and staff roll: the step moves the balls and camera from these
static bool ending_floats_fair(const World& world) {
    const Ending& ending = world.ending;
    const EndingAim& aim = ending.aim;
    const EndingGate& gate = ending.gate;
    bool sound = fair(ending.seconds) && fair(ending.face) && fair(ending.face_side) && fair(aim.eye) &&
                 slow(aim.eye_vel) && fair(aim.eye_at) && fair(aim.look) && slow(aim.look_vel) && fair(aim.look_at) &&
                 fair(gate.pos) && fair(gate.wall) && slow(gate.wall_vel) && fair(gate.shake);
    for (const EndingActor& actor : ending.actors) {
        sound = sound && fair(actor.pos) && slow(actor.vel) && fair(actor.look) && fair(actor.fraction);
    }
    for (const RollPlayer& roll : world.roll.players) {
        sound = sound && fair(roll.at) && fair(roll.last) && slow(roll.vel_x) && fair(roll.roll) && slow(roll.speed) &&
                fair(roll.scroll) && fair(roll.hit_timer);
        for (const RollLetter& letter : roll.letters) {
            sound = sound && fair(letter.height) && slow(letter.fall) && fair(letter.drop_at);
        }
    }
    return sound;
}

// game 2's staff roll: the step moves the balls and camera from these
bool staff_roll2_floats_fair(const StaffRoll2& roll) {
    bool sound = true;
    for (const Roll2Player& mine : roll.players) {
        sound = sound && fair(mine.ball) && fair(mine.last_ball) && slow(mine.ball_vel) && fair(mine.eye) && fair(mine.look) &&
                fair(mine.scale) && fair(mine.ring_scale) && fair(mine.cam_radius) && fair(mine.confetti_speed) &&
                fair(mine.confetti_rise) && fair(mine.scroll) && fair(mine.last_scroll) && fair(mine.timer);
        for (const Roll2Letter& letter : mine.flying) {
            sound = sound && fair(letter.y) && slow(letter.vel_y) && fair(letter.scale);
        }
        for (const Roll2Item& item : mine.rows) {
            sound = sound && fair(item.pos) && fair(item.scale);
        }
        for (const Roll2Item& item : mine.drop) {
            sound = sound && fair(item.pos) && fair(item.scale);
        }
        for (const Roll2Item& item : mine.pickups) {
            sound = sound && fair(item.pos) && fair(item.scale);
        }
    }
    return sound;
}

// every float of a world from another machine
static bool floats_are_fair(const World& world) {
    bool sound = ending_floats_fair(world) && staff_roll2_floats_fair(world.roll2);
    for (const Jamabar& bar : world.jamabars) {
        sound = sound && fair(bar.offset) && fair(bar.speed) && fair(bar.at) && fair(bar.prev_at);
    }
    for (const Glove& glove : world.gloves) {
        sound = sound && glove.state <= GloveState::spin;
    }
    for (const GroupPose& pose : world.groups) {
        sound = sound && fair(pose.pos) && fair(pose.prev_pos) && fair(pose.transform) &&
                fair(pose.prev_transform) && fair(pose.seesaw_angle) && fair(pose.seesaw_prev_angle) &&
                fair(pose.seesaw_vel);
    }
    for (const SwitchState& state : world.switches) {
        sound = sound && fair(state.down) && fair(state.speed);
    }
    for (const Player& player : world.players) {
        const PlayCamera& camera = player.camera;
        sound = sound && fair(player.up) && fair(camera.eye) && fair(camera.look_at) && fair(camera.eye_vel) &&
                fair(camera.trail);
    }
    for (const Ball& ball : world.balls) {
        sound = sound && fair(ball.pos) && fair(ball.prev_pos) && fair(ball.vel) && fair(ball.transform) &&
                fair(ball.prev_transform) && fair(ball.spin) && fair(ball.monkey) && fair(ball.hit_speed);
    }
    for (const Cue& cue : world.cues) {
        sound = sound && fair(cue.pos);
    }
    const Race& race = world.race;
    // a lap's length bounds a walk round the track ten units at a time
    sound = sound && fair(race.dist_per_unit) && race.length >= 0 && race.length < 1e5f &&
            (race.started == 0 || race.length >= 1);
    for (const Racer& racer : race.racers) {
        sound = sound && fair(racer.path_pos) && fair(racer.drag) && fair(racer.push) && fair(racer.radius) &&
                fair(racer.dist) && fair(racer.prev_dist) && fair(racer.lap_dist) && fair(racer.raw_dist) &&
                fair(racer.raw_prev_dist) && fair(racer.raw_lap_dist) && fair(racer.total_dist) &&
                fair(racer.line_dist) && fair(racer.line_pos) && fair(racer.cube) && fair(racer.flash_pos);
    }
    for (const RaceItem& item : race.items) {
        sound = sound && fair(item.pos) && fair(item.prev_pos) && fair(item.vel) && fair(item.radius);
    }
    const Target& target = world.target;
    sound = sound && fair(target.wind) && fair(target.wind_strength) && fair(target.wheel_speed) &&
            target.game <= Game::two;
    for (const Flier& flier : target.fliers) {
        sound = sound && fair(flier.spread) && fair(flier.lift) && fair(flier.air_speed) && fair(flier.tumble);
    }
    for (const TargetItem& item : target.items) {
        sound = sound && fair(item.pos) && fair(item.vel);
    }
    return sound;
}

// the parts of a race the step counts on
static bool race_is_whole(const Race& race) {
    bool sound = race.started <= race_tracks;
    for (const RaceItem& item : race.items) {
        sound = sound && item.state <= RaceItemState::gone;
    }
    // a racer still going counts its steps into the lap it is on
    const bool racing = race.track < race_tracks && race.started == race.track + 1;
    for (const Racer& racer : race.racers) {
        sound = sound && (!racing || racer.finished || racer.lap < race_course(race.game, race.track).laps);
    }
    return sound;
}

// what the view indexes by: the ending's states, monkeys, motions and the joints its camera follows
static bool ending_is_sound(const Ending& ending) {
    constexpr int joints = body_bones;
    bool sound = ending.kind <= EndingKind::expert && ending.state <= EndingState::done &&
                 (ending.next_state <= static_cast<std::uint8_t>(EndingState::done) || ending.next_state == 0xFF) &&
                 ending.talker < 4 && ending.line <= 4 && ending.lines <= 4 && ending.line + ending.lines <= 4 &&
                 ending.page_lines <= 4 && ending.box <= 2 &&
                 ending.banana <= 2 && ending.gate.state <= 6 && ending.aim.glide <= ending_glide_face && ending.aim.eye_actor < 4 && ending.aim.look_actor < 4 &&
                 ending.aim.eye_joint < joints && ending.aim.look_joint < joints && ending.aim.eye_mode <= 3 &&
                 ending.aim.look_mode <= 3;
    for (const EndingActor& actor : ending.actors) {
        sound = sound && (actor.monkey <= 3 || actor.monkey == 0xFF) && actor.motion >= -1 &&
                actor.motion < ending_motion_codes && actor.next_motion >= -1 && actor.next_motion < ending_motion_codes &&
                actor.playing >= -1 && actor.playing < ending_motion_codes && actor.ball >= -1 && actor.ball <= 3 &&
                actor.looks <= 2 && actor.held <= ending_held_meemee && actor.frame >= 0;
    }
    return sound;
}

bool world_is_sound(const World& world) {
    bool sound = world.leader < max_players && world.cue_count <= world.cues.size() &&
                 world.game <= Game::two && world.started_game <= Game::two &&
                 world.screen <= Screen::cutscene && world.cutscene < author_cutscenes && world.phase <= StagePhase::play &&
                 world.menu.page < MenuPage::count && world.end <= StageEnd::goal_replay && world.replay_steps <= 300 && name_entry2_is_sound(world.names2) && ending_is_sound(world.ending) && name_entry_is_sound(world.names) && staff_roll_is_sound(world.roll) && staff_roll2_is_sound(world.roll2) &&
                 world.run.course <= Course::story && world.run.practice <= 1 && world.story_world < 10 && world.story_watch <= 1 &&
                 world.turns <= 1 && world.target_length <= 2 && world.golf_course <= 2 && world.golf_match <= 1 &&
                 world.bowling_challenge <= 1 && world.bowling_special <= 3 && world.bowling_rule <= 2 && world.glove_toy <= glove_each_picks && world.allow_invasions <= 1 && world.cutscenes_off <= 1 && world.theatre <= 3 &&
                 world.party_fall_out <= FallOut::fast &&
                 world.bot_invaders <= bot_invaders_always && world.invasion.bot <= 1 &&
                 world.invasion.bot_name < phantom_names &&
                 world.invasion.brain.mode < static_cast<InvaderMode>(invader_modes) &&
                 world.invasion.brain.target < max_players &&
                 world.invasion.player < max_players && world.invasion.phase <= InvasionPhase::leaving &&
                 world.invasion.end <= InvasionEnd::invader_won &&
                 world.ready_steps <= fly_in_steps + countdown_steps;
    // scores the screens count up and multiply
    constexpr int most_score = 100000000;
    for (const PlayerScore& score : world.scores) {
        sound = sound && score.score < most_score && score.score > -most_score &&
                score.clear_score < most_score && score.clear_score > -most_score &&
                score.floor_score < most_score && score.floor_score > -most_score;
    }
    sound = sound && world.menu.cursor < menu_count(world, world.menu.page);
    for (const std::uint8_t stage : world.story_order) {
        sound = sound && stage < 10;
    }
    sound = sound && boat_rules_sound(world.boat_rules) && boat_is_sound(world.boat) &&
                    shot_rules_sound(world.shot_rules) && shot_is_sound(world.shot) &&
                    commend_is_sound(world.commend);
    for (const Player& player : world.players) {
        sound = sound && player.here <= 1 && player.watching <= 1 && player.play_soon <= 1 && player.monkey < 4 &&
                player.ball_colour < 10 && player.glove <= 1 &&
                player.fall_out <= FallOut::instant && player.record <= record_most &&
                player.phase <= PlayerPhase::play &&
                player.camera.state <= CameraState::fall_out;
    }
    for (const Ball& ball : world.balls) {
        sound = sound && ball.player < max_players && ball.state <= BallState::goal &&
                ball.goal_kind <= GoalKind::red;
    }
    for (const Cue& cue : world.cues) {
        sound = sound && cue.player < max_players && cue.kind <= last_cue_kind;
    }
    for (const Glove& glove : world.gloves) {
        sound = sound && glove.state <= GloveState::spin;
    }
    for (const GroupPose& pose : world.groups) {
        sound = sound && pose.mode <= GroupMode::fast_backward;
    }
    for (const SwitchState& state : world.switches) {
        sound = sound && state.phase <= SwitchPhase::down;
    }
    const Rush& rush = world.rush;
    sound = sound && rush.next <= CourseMode::race && rush.mode <= CourseMode::race &&
            rush.scored <= CourseMode::race &&
            rush.picked_course <= static_cast<std::uint8_t>(Course::story);
    const auto fair = [&](std::int32_t value) { return value < most_score && value > -most_score; };
    for (const RushPlayer& player : rush.players) {
        sound = sound && player.place <= max_players && fair(player.best) && fair(player.last) &&
                fair(player.points) && fair(player.before);
    }
    sound = sound && race_is_sound(world.race) && race_is_whole(world.race) && race_rules_sound(world.race_rules) &&
            bowling_is_sound(world.bowling) && billiards_is_sound(world.billiards) && world.bowling.game <= Game::two &&
            world.billiards_rules.rule < PoolRule::count &&
            world.billiards_rules.racks < 50 && world.billiards_rules.level < 5 && world.billiards_rules.together <= 1 &&
            baseball_is_sound(world) && tennis_is_sound(world);
    const Target& target = world.target;
    sound = sound && target.phase <= TargetPhase::results && target.stage < target_stages &&
            target.item_count <= max_target_items && target.prize <= TargetPrize::bombs &&
            target.wheel <= WheelState::leave && target.wheel_pick < wheel_slots;
    for (const TargetPrize prize : target.wheel_prizes) {
        sound = sound && prize <= TargetPrize::bombs;
    }
    for (const Flier& flier : target.fliers) {
        sound = sound && flier.score < most_score && flier.score > -most_score &&
                flier.uncounted < most_score && flier.uncounted > -most_score && flier.points < most_score &&
                flier.points > -most_score && flier.flies <= 1 && flier.state <= FlierState::missed && flier.held < TargetPower::count &&
                flier.power < TargetPower::count && flier.score_items <= 4;
    }
    for (const TargetItem& item : target.items) {
        sound = sound && item.kind <= TargetItemKind::stop && item.group < max_groups;
    }
    const Golf& golf = world.golf;
    sound = sound && golf.phase <= GolfPhase::leaving && golf.hole < golf_holes && golf.game <= Game::two &&
            golf.first_hole < golf_holes && golf.last_hole < golf_holes && golf.up < max_players;
    for (const Golfer& golfer : golf.golfers) {
        sound = sound && golfer.state <= GolferState::done && golfer.camera <= GolfCamera::still &&
                golfer.club < golf_clubs2 && golfer.lie <= 3;
    }
    // stage-hash: off
    sound = sound && party_ranking1_is_sound(world.ranking1);
    // stage-hash: on
    return sound && fight_is_sound(world) && dogfight_is_sound(world) && soccer_is_sound(world) && floats_are_fair(world);
}
