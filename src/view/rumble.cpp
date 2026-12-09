#include "view/rumble.hpp"

#include "world/billiards.hpp"
#include "world/boat.hpp"
#include "world/bowling.hpp"
#include "world/dogfight.hpp"
#include "world/fight.hpp"
#include "world/golf.hpp"
#include "world/shot.hpp"
#include "world/soccer.hpp"
#include "world/target.hpp"
#include "world/tennis.hpp"

#include <algorithm>

namespace {

constexpr float frames_a_second = 60; // the originals' FPS (decomp2: lbl_80198B34, lbl_80198B38)
constexpr float boat_vortex_reach = 5.5f; // decomp2: boatVortexDist (boat_items.cpp's whirl_radius)

// decomp: vibration_control: in one frame the longest ask wins, a stop over everything
void ask(std::vector<RumbleAsk>& asks, int player, int frames) {
    if (player < 0 || player >= max_players || frames > 180) {
        return;
    }
    for (RumbleAsk& one : asks) {
        if (one.player == player) {
            one.frames = static_cast<std::int16_t>(one.stop ? 0 : std::max<int>(one.frames, frames));
            return;
        }
    }
    asks.push_back({static_cast<std::uint8_t>(player), 0, static_cast<std::int16_t>(frames)});
}

void ask_stop(std::vector<RumbleAsk>& asks, int player) {
    if (player < 0 || player >= max_players) {
        return;
    }
    for (RumbleAsk& one : asks) {
        if (one.player == player) {
            one.stop = 1;
            one.frames = 0;
            return;
        }
    }
    asks.push_back({static_cast<std::uint8_t>(player), 1, 0});
}

int ball_player(const World& world, int ball) {
    return ball >= 0 && ball < max_balls && world.balls[static_cast<std::size_t>(ball)].used
               ? world.balls[static_cast<std::size_t>(ball)].player
               : -1;
}

// the used ball nearest a place, but not `not_ball`: who else was in a bump the cue names one of
int nearest_ball(const World& world, Vec3 pos, int not_ball) {
    int best = -1;
    float best_far = 0;
    for (int i = 0; i < max_balls; ++i) {
        const Ball& ball = world.balls[static_cast<std::size_t>(i)];
        if (!ball.used || i == not_ball) {
            continue;
        }
        const Vec3 d = ball.pos - pos;
        const float far = dot(d, d);
        if (best < 0 || far < best_far) {
            best = i;
            best_far = far;
        }
    }
    return best;
}

// decomp: ball_func's hard hits; decomp2: the same, and pilot2_fn_7B70 for Target 2
void hard_hits(std::vector<RumbleAsk>& asks, const World& world) {
    const bool golf2 = world.screen == Screen::golf && world.golf.game == Game::two;
    for (const Ball& ball : world.balls) {
        // a course's ball while the stage is on (the staff roll and the endings have their own)
        if (!ball.used || ball.hit_speed >= -0.11f ||
            (world.screen == Screen::stage && (ball.state != BallState::play || world.end != StageEnd::none))) {
            continue;
        }
        ask(asks, ball.player, golf2 ? 30 : static_cast<int>((0.2f - ball.hit_speed) * frames_a_second));
    }
}

// the original's sound numbers in a CueKind::sound
int sound_id(const Cue& cue) {
    return cue.value & 0x7FF;
}

void fight_cue(std::vector<RumbleAsk>& asks, const World& world, const Cue& cue) {
    const auto kind = static_cast<FightCue>(cue.value & 0xFF);
    if (kind == FightCue::hit) {
        // decomp: mini_fight_stobj.c, decomp2: mini_fight.c: f is how hard, less 0.02
        const float f = static_cast<float>(cue.value >> 10) / 100 - 0.02f;
        if (f <= 0) {
            return;
        }
        ask(asks, cue.player, static_cast<int>(frames_a_second * (0.2f + 0.5f * f)));
        int attacker_ball = -1;
        for (int i = 0; i < max_balls; ++i) {
            attacker_ball = attacker_ball < 0 && world.balls[static_cast<std::size_t>(i)].used &&
                                    world.balls[static_cast<std::size_t>(i)].player == cue.player
                                ? i
                                : attacker_ball;
        }
        ask(asks, ball_player(world, nearest_ball(world, cue.pos, attacker_ball)),
            static_cast<int>(frames_a_second * (0.2f + f)));
    } else if (kind == FightCue::thump) {
        ask(asks, cue.player, static_cast<int>(frames_a_second * (0.2f + 0.5f * 0.05f))); // mini_fight_2.c: no f
    }
}

void target_cue(std::vector<RumbleAsk>& asks, const World& world, const Cue& cue) {
    switch (static_cast<TargetCue>(cue.value)) {
    case TargetCue::open: // decomp: mini_pilot.c's take-off
    case TargetCue::shut: // decomp: pilot_ball_fall
        ask(asks, cue.player, 10);
        break;
    case TargetCue::splash:
        ask(asks, cue.player, 20);
        break;
    case TargetCue::bomb: // decomp: item_pilot.c's items 3 and 4
    case TargetCue::spike:
        ask(asks, cue.player, 28);
        break;
    case TargetCue::bump: // decomp2: mini_pilot.c, two balls: both
        if (world.target.game == Game::two) {
            ask(asks, ball_player(world, cue.player), 10);
            ask(asks, ball_player(world, nearest_ball(world, cue.pos, cue.player)), 10);
        }
        break;
    default:
        break;
    }
}

void billiards_cue(Rumble& rumble, std::vector<RumbleAsk>& asks, const World& world, const Cue& cue) {
    switch (static_cast<BilliardsCue>(cue.value & 0xFF)) {
    case BilliardsCue::shot:
        rumble.billiards_waiting = 1;
        break;
    case BilliardsCue::ball_hit: // decomp: the cue ball about to meet the right ball first
        if (rumble.billiards_waiting && world.billiards.first_hit == world.billiards.target) {
            ask(asks, cue.player, 10);
        }
        rumble.billiards_waiting = 0;
        break;
    case BilliardsCue::cushion:
        ask(asks, cue.player, 7);
        break;
    default:
        break;
    }
}

void bowling_cue(std::vector<RumbleAsk>& asks, const Cue& cue) {
    const auto kind = static_cast<BowlingCue>(cue.value & 0xFF);
    const float above = static_cast<float>(cue.value >> 8);
    if (kind == BowlingCue::land) { // decomp: mini_bowling_2.c
        const int frames = static_cast<int>(std::min(25 * above / 99, 25.0f));
        if (frames >= 2) {
            ask(asks, cue.player, frames);
        }
    } else if (kind == BowlingCue::ball_pin) { // decomp: mini_bowling_5.c
        ask(asks, cue.player, static_cast<int>(std::clamp(15 * above / 100, 2.0f, 15.0f)));
    }
}

void golf_cue(std::vector<RumbleAsk>& asks, const World& world, const Cue& cue) {
    switch (static_cast<GolfCue>(cue.value)) {
    case GolfCue::at_cup:
        ask(asks, cue.player, 30);
        break;
    case GolfCue::holed:
        ask_stop(asks, cue.player);
        break;
    case GolfCue::hit: // decomp2: mini_golf_6.c, by the power's third
        if (world.golf.game == Game::two && cue.player < max_players) {
            const float power = world.golf.golfers[cue.player].power;
            ask(asks, cue.player, static_cast<int>((power < 0.333333f ? 0.2f : power < 0.6666666f ? 0.3f : 0.4f) *
                                                   frames_a_second));
        }
        break;
    default:
        break;
    }
}

void dogfight_cue(std::vector<RumbleAsk>& asks, const Cue& cue) {
    switch (static_cast<DogfightCue>(cue.value & 0xFF)) {
    case DogfightCue::splash:
        ask(asks, cue.player, 20);
        break;
    case DogfightCue::hit:
        ask(asks, cue.player, 10);
        break;
    case DogfightCue::bump: // decomp2: dogfight_ball_collisions, both
        ask(asks, cue.player, 10);
        ask(asks, cue.value >> 8 & 7, 10);
        break;
    case DogfightCue::blast:
        if ((cue.value >> 8 & 3) == 2) { // in a plane, not at the stage
            ask(asks, cue.player, 30);
        }
        break;
    default:
        break;
    }
}

void boat_cue(std::vector<RumbleAsk>& asks, const World& world, const Cue& cue) {
    const int frames = static_cast<int>(0.3f * frames_a_second);
    if (cue.value == boat_cue_hit || cue.value == boat_cue_whale) {
        ask(asks, cue.player, frames);
    } else if (cue.value == boat_cue_bump) {
        ask(asks, cue.player, frames);
        ask(asks, ball_player(world, nearest_ball(world, cue.pos, cue.player)), frames);
    }
}

// decomp2: boat_obst.c: into someone else's vortex; boat_coli.c: a wall
void boat_state(Rumble& rumble, std::vector<RumbleAsk>& asks, const World& world) {
    const int frames = static_cast<int>(0.3f * frames_a_second);
    for (int i = 0; i < max_players; ++i) {
        const Ball& ball = world.balls[static_cast<std::size_t>(i)];
        const Boater& boater = world.boat.boaters[static_cast<std::size_t>(i)];
        bool in = false;
        for (const BoatWhirl& whirl : world.boat.whirls) {
            const Vec3 d = whirl.pos - ball.pos;
            in = in || (ball.used && whirl.steps > 0 && whirl.owner != i && boater.depth >= 0 &&
                        dot(d, d) <= boat_vortex_reach * boat_vortex_reach);
        }
        if (in && !rumble.in_whirl[static_cast<std::size_t>(i)]) {
            ask(asks, ball.player, frames);
        }
        rumble.in_whirl[static_cast<std::size_t>(i)] = in;
        if (ball.used && ball.hit_speed < -0.06f) {
            ask(asks, ball.player, frames);
        }
    }
}

void soccer_cue(std::vector<RumbleAsk>& asks, const World& world, const Cue& cue) {
    const auto kind = static_cast<SoccerCue>(cue.value & 0x3F);
    if (kind != SoccerCue::touch && kind != SoccerCue::flick && kind != SoccerCue::pass && kind != SoccerCue::shot) {
        return;
    }
    // decomp2: futsal_rumble: the team's person, here the one who runs the man with the ball
    const Soccer& soccer = world.soccer;
    const int man = soccer.state.ball_player;
    for (int p = 0; p < max_players && man >= 0; ++p) {
        if (soccer.man_of[static_cast<std::size_t>(p)] == man) {
            ask(asks, p, 7);
        }
    }
}

void tennis_cue(std::vector<RumbleAsk>& asks, const World& world, const Cue& cue) {
    if (static_cast<TennisCue>(cue.value & 0xFF) != TennisCue::hit || world.tennis.hitter >= tennis_most) {
        return;
    }
    const std::uint8_t player = world.tennis.players[world.tennis.hitter].player; // decomp2: tn_ball.c
    if (player != tennis_computer) {
        ask(asks, player, 8);
    }
}

void shot_cue(std::vector<RumbleAsk>& asks, const Cue& cue) {
    const int kind = cue.value & 0xFF;
    if (kind == shot_cue_fire) { // decomp2: shooting_gun.c: 0.1 s by A (ours can't tell)
        ask(asks, cue.player, static_cast<int>(0.1f * frames_a_second));
    } else if (kind == shot_cue_hurt) {
        ask(asks, cue.player, static_cast<int>(0.4f * frames_a_second));
    }
}

// decomp2: golf_ball_moving: a ball resting on the tee in the turn's intro bounces there, 30 for
// a bounce up faster than 0.1. Seen as a ball falling straight down that has landed that hard
void golf_tee_bounce(const Rumble& rumble, std::vector<RumbleAsk>& asks, const World& world) {
    for (int i = 0; i < max_balls; ++i) {
        const Ball& ball = world.balls[static_cast<std::size_t>(i)];
        const Golfer& golfer = world.golf.golfers[static_cast<std::size_t>(ball.player % max_players)];
        const Vec3 was = rumble.ball_vel[static_cast<std::size_t>(i)];
        if (!ball.used || !rumble.ball_used[static_cast<std::size_t>(i)] || golfer.state >= GolferState::swing ||
            ball.vel.x != 0 || ball.vel.z != 0 || was.x != 0 || was.z != 0) {
            continue;
        }
        // the original turns the landing round at 0.45 of it; ours may land softer
        if (was.y < 0 && ball.vel.y >= 0 && -0.45f * was.y > 0.1f) {
            ask(asks, ball.player, 30);
        }
    }
}

} // namespace

void step_rumble(Rumble& rumble, const World& seen, std::vector<RumbleAsk>& asks) {
    asks.clear();
    const Screen screen = seen.screen;
    // the balls' hard hits
    if (screen == Screen::stage || screen == Screen::race || screen == Screen::fight || screen == Screen::target ||
        screen == Screen::golf) {
        hard_hits(asks, seen);
    }
    if (screen == Screen::boat) {
        boat_state(rumble, asks, seen);
    }
    // game 2's staff roll: a letter hit. decomp2: fn_2_189B0
    for (int p = 0; p < max_players; ++p) {
        const std::int32_t hits = seen.roll2.players[static_cast<std::size_t>(p)].letter_hits;
        if (screen == Screen::stage && seen.end == StageEnd::staff_roll2 && hits > rumble.letter_hits[static_cast<std::size_t>(p)]) {
            ask(asks, p, 5);
        }
        rumble.letter_hits[static_cast<std::size_t>(p)] = hits;
    }
    // what happened
    for (int i = 0; i < seen.cue_count; ++i) {
        const Cue& cue = seen.cues[static_cast<std::size_t>(i)];
        switch (cue.kind) {
        case CueKind::bumper: // decomp: stobj.c
            ask(asks, cue.player, 30);
            break;
        case CueKind::sound:
            if (screen == Screen::stage && seen.end == StageEnd::staff_roll && sound_id(cue) == 0x17) {
                ask(asks, cue.player, 30); // decomp: credits.c, a letter hit
            } else if (screen == Screen::race && (sound_id(cue) == 0x17 || sound_id(cue) == 0x18)) {
                ask(asks, ball_player(seen, cue.player), seen.race.game == Game::two ? 18 : 10); // a bump
            } else if (screen == Screen::race && cue.value == ((5 + 16) << 11 | 0x1C)) {
                ask(asks, ball_player(seen, cue.player), 30); // decomp: race_start_hit
            }
            break;
        case CueKind::fight:
            fight_cue(asks, seen, cue);
            break;
        case CueKind::target:
            target_cue(asks, seen, cue);
            break;
        case CueKind::billiards:
            billiards_cue(rumble, asks, seen, cue);
            break;
        case CueKind::bowling:
            bowling_cue(asks, cue);
            break;
        case CueKind::golf:
            golf_cue(asks, seen, cue);
            break;
        case CueKind::dogfight:
            dogfight_cue(asks, cue);
            break;
        case CueKind::boat:
            boat_cue(asks, seen, cue);
            break;
        case CueKind::soccer:
            soccer_cue(asks, seen, cue);
            break;
        case CueKind::tennis:
            tennis_cue(asks, seen, cue);
            break;
        case CueKind::shot:
            shot_cue(asks, cue);
            break;
        default:
            break;
        }
    }
    // what no cue tells, from the balls a step ago
    if (screen == Screen::golf && seen.golf.game == Game::two) {
        golf_tee_bounce(rumble, asks, seen);
    }
    for (int i = 0; i < max_balls; ++i) {
        const Ball& ball = seen.balls[static_cast<std::size_t>(i)];
        rumble.ball_used[static_cast<std::size_t>(i)] = ball.used;
        rumble.ball_pos[static_cast<std::size_t>(i)] = ball.pos;
        rumble.ball_vel[static_cast<std::size_t>(i)] = ball.vel;
    }
    // an ask of 2 frames or less runs none
    asks.erase(std::remove_if(asks.begin(), asks.end(), [](const RumbleAsk& a) { return !a.stop && a.frames <= 2; }),
               asks.end());
}

int rumble_ms(const RumbleAsk& ask) {
    return ask.stop ? 0 : (ask.frames - 2) * 1000 / 60;
}
