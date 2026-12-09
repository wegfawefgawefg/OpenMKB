// The computer's fighters: a pad of their own, steered by 27 numbers (game 2's: fight2_brain.cpp) that change from round to
// round. decomp: mini_fight_13.c
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/step.hpp"

#include <algorithm>

// what each number is for, by where the original has it
enum : int {
    attack_again,   // nearer the middle than the target by this: attack
    retreat_beyond, // farther out than the target by this: back to the middle
    own_speed,      // how much of its own speed it allows for
    their_speed,
    edge_ahead,     // how far ahead it looks for the edge
    glove_lead,     // steps ahead it reckons its glove will be
    target_lead,
    brake,          // against its own speed
    retreat_brake,
    dodge,
    dodge_near,
    dodge_side,
    to_middle,
    edge_lead,
    edge_pull,
    retreat_ahead,
    edge_lead_far,
    item_pull,
    item_near,
    rank_weight,
    late_anger,     // the end of the round makes it this much keener
    distance_scale,
    lead_weight,
    revenge,
    box_weight,
    unused,
    punch_hold, // seconds
};

// decomp: fight_cpu_roll_personality
static constexpr int numbers1 = 27;
static constexpr float base_numbers[numbers1] = {
    0.0f, 5.27f, 3.0f, 6.6f, 0.4f, 12.0f, 22.2f, 0.25f, 0.9f, 0.5f, 0.06666667f, -2.0f, 0.0161f, 24.0f,
    52.6f, 2.1f, 15.0f, 0.571f, 0.571f, 1.08f, 3.66f, 2.19f, 0.9f, 7.45f, 30.0f, 1.5f, 0.25f};

static void reroll(World& world, Brain& brain) {
    for (int i = 0; i < numbers1; ++i) {
        brain.factors[i] = 1.0f + 0.4f * (random_part(world) - 0.5f);
        brain.numbers[i] *= brain.factors[i];
    }
}

void new_brain(World& world, int player) {
    if (world.fight.game == Game::two) {
        new_brain2(world, player);
        return;
    }
    Brain& brain = world.fight.fighters[player].brain;
    brain = {};
    std::copy(std::begin(base_numbers), std::end(base_numbers), brain.numbers.begin());
    reroll(world, brain);
}

// the best push on the way they went; the rest move halfway to the best. decomp: fight_cpu_breed
void breed_brains(World& world) {
    if (world.fight.game == Game::two) {
        breed_brains2(world);
        return;
    }
    auto& fighters = world.fight.fighters;
    int best = max_players;
    int computers = 0;
    for (const Fighter& fighter : fighters) {
        if (fighter.in && fighter.computer) {
            computers += 1;
            best = std::min<int>(best, fighter.rank);
        }
    }
    if (computers == 0) {
        return;
    }
    std::array<float, numbers1> average = {};
    int count = 0;
    for (const Fighter& fighter : fighters) {
        if (fighter.in && fighter.computer && fighter.rank == best) {
            count += 1;
            for (int i = 0; i < numbers1; ++i) {
                average[i] += fighter.brain.numbers[i];
            }
        }
    }
    for (float& number : average) {
        number /= static_cast<float>(count);
    }
    if (computers == 1 && best != 0) {
        best -= 1;
    }
    for (Fighter& fighter : fighters) {
        if (!fighter.in || !fighter.computer) {
            continue;
        }
        Brain& brain = fighter.brain;
        if (fighter.rank == best) {
            for (int i = 0; i < numbers1; ++i) {
                brain.numbers[i] *= brain.factors[i];
            }
        } else {
            for (int i = 0; i < numbers1; ++i) {
                brain.numbers[i] = 0.5f * (average[i] + brain.numbers[i]);
            }
            reroll(world, brain);
        }
    }
}

// the opponent or box worth going for. decomp: fight_cpu_pick_target
static void pick_target(World& world, int player) {
    Fight& fight = world.fight;
    const Fighter& me = fight.fighters[player];
    Brain& brain = fight.fighters[player].brain;
    const auto& n = brain.numbers;
    const Ball& ball = world.balls[player];
    float best = -10000;
    brain.target = brain.target_vel = {};
    brain.target_radius = 0;
    brain.nearest = 10000;
    const float left = static_cast<float>(fight.clock) / static_cast<float>(std::max(fight.clock_start, 1));
    const float keen = n[late_anger] + (1 - n[late_anger]) * left;
    for (int i = 0; i < max_players; ++i) {
        const Fighter& other = fight.fighters[i];
        if (i == player || !is_fighting(world, i) || other.invincible > 0) {
            continue;
        }
        const Ball& them = world.balls[i];
        float score = n[rank_weight] * static_cast<float>(1 << std::max(0, 4 - other.rank)) * keen;
        if (other.wins > me.wins) {
            score += n[lead_weight] * static_cast<float>(1 << std::min(other.wins - me.wins, 8));
        }
        const float apart = distance(ball.pos, them.pos);
        brain.nearest = std::min(brain.nearest, apart - ball_radius);
        score *= 1 / (1 + apart * (1 / n[distance_scale]));
        const int credit = me.credit[i];
        if (credit != 0) {
            score *= 1 + static_cast<float>(credit) * ((n[revenge] - 1) / 90.0f);
        }
        if (score > best) {
            best = score;
            brain.target = them.pos;
            brain.target_vel = them.vel;
            brain.target_radius = ball_radius;
        }
    }
    for (int i = 0; i < max_boxes; ++i) {
        const FightBox& box = fight.boxes[i];
        if (!box.there || box.gone_steps > 0 || me.glove.box_wait[i] > 0) {
            continue;
        }
        const float apart = distance(ball.pos, box.pos);
        brain.nearest = std::min(brain.nearest, apart - box_radius);
        const float score = n[box_weight] / (1 + apart * (1 / n[distance_scale]));
        if (score > best) {
            best = score;
            brain.target = box.pos;
            brain.target_vel = box.vel;
            brain.target_radius = box_radius;
        }
    }
}

bool floor_ahead(const World& world, const Stage& stage, Vec3 at) {
    const FloorHit floor = find_floor(world, stage, at);
    return floor.hit && floor.pos.y >= stage.fall_out_y;
}

// toward the items it is coming up on
static Vec3 item_pull_of(const World& world, const Ball& ball, const Brain& brain) {
    Vec3 pull = {};
    for (const FightItem& item : world.fight.items) {
        if (!item.there) {
            continue;
        }
        Vec3 to = item.pos - ball.pos;
        const float apart = normalize(to);
        if (apart < ball_radius + item.radius) {
            continue;
        }
        const float closing = dot_fused(to, ball.vel - item.vel);
        if (closing <= 0) {
            continue;
        }
        const float weight = 1 / (apart / (closing * brain.numbers[item_near]) + 1);
        pull = pull + to * weight;
    }
    return pull * brain.numbers[item_pull];
}

Vec3 ahead_of(const Ball& ball, float how_far) {
    const float going = dot_normalized(ball.pos, ball.vel);
    return going < 0 ? Vec3{0, 0, 0} : with_length(ball.pos, how_far * going);
}

static Vec3 flat(Vec3 v) {
    return {v.x, 0, v.z};
}

// decomp: fight_cpu_think
static void decide(World& world, const Stage& stage, int player) {
    Fighter& fighter = world.fight.fighters[player];
    Brain& brain = fighter.brain;
    const auto& n = brain.numbers;
    const Ball& ball = world.balls[player];
    pick_target(world, player);

    if (!brain.retreats) {
        const Vec3 ahead = ahead_of(ball, n[edge_ahead]);
        brain.retreats = !ball.on_ground || length(brain.target) - length(ball.pos) > n[retreat_beyond] ||
                         !floor_ahead(world, stage, ahead + ball.pos + ball.vel * n[edge_lead]);
    } else {
        brain.hold = 0;
        brain.retreats = !(length(brain.target) - length(ball.pos) > n[attack_again]);
    }

    bool punch = false;
    Vec3 want = {};
    if (!brain.retreats) {
        const Glove& glove = fighter.glove;
        const float reach = glove_reach(glove);
        Vec3 aim = with_length(glove.punching ? glove.aim : brain.stick, reach);
        aim = aim + ball.pos + ball.vel * n[glove_lead];
        Vec3 there = brain.target + brain.target_vel * n[target_lead];
        Vec3 glove_from = glove.pos, target_from = brain.target;
        if (stop_where_they_touch(glove_from, aim, target_from, there, glove_radius(glove), brain.target_radius)) {
            brain.hold = static_cast<std::uint8_t>(60 * n[punch_hold]);
        }
        if (glove.spin_left > 0 && brain.nearest - reach < glove_radius(glove)) {
            brain.hold = static_cast<std::uint8_t>(60 * n[punch_hold]);
        }
        const Vec3 to = flat(brain.target - ball.pos);
        Vec3 way = to;
        normalize(way);
        Vec3 rel = flat(brain.target_vel * n[their_speed] - ball.vel * n[own_speed]);
        const float along = dot_fused(rel, way);
        if (along < 0) {
            rel = rel + way * (along * -0.8f);
        }
        want = want + (to - rel);
        want = want + flat(-ball.vel) * n[brake];
        want = want + item_pull_of(world, ball, brain);
        if (brain.hold > 0) {
            brain.hold -= 1;
            punch = true;
        }
    } else {
        want = want + flat(-ball.vel) * n[retreat_brake];
        want = want + flat(-ball.pos) * n[to_middle];
        const Vec3 ahead = ahead_of(ball, n[retreat_ahead]);
        if (!floor_ahead(world, stage, ahead + ball.pos + ball.vel * n[edge_lead])) {
            want = want + with_length(flat(-ball.pos), 0.01f + length(ball.vel)) * n[edge_pull];
            if (!floor_ahead(world, stage, ahead + ball.pos + ball.vel * n[edge_lead_far]) && ball.on_ground) {
                punch = true; // a punch brakes
            }
        }
        // out of the way of those coming at it
        Vec3 dodges = {};
        for (int i = 0; i < max_players; ++i) {
            if (i == player || !is_fighting(world, i)) {
                continue;
            }
            const Ball& them = world.balls[i];
            float speed = length(them.vel);
            if (speed < 0.01f) {
                continue;
            }
            Vec3 away = ball.pos - them.pos;
            const float apart = normalize(away);
            if (dot_fused(away, them.vel) < 0) {
                continue;
            }
            speed /= n[dodge_near] * apart;
            Vec3 side = ball.vel;
            if (side.x == 0 && side.y == 0 && side.z == 0) {
                side = {-away.z, away.y, away.x};
            }
            normalize(side);
            const float push = n[dodge_side] * dot_fused(away, side);
            side = {side.x + push * away.x, 0, side.z + push * away.z};
            dodges = dodges + with_length(side, speed);
        }
        want = want + dodges * n[dodge];
        want = want + item_pull_of(world, ball, brain);
    }
    if (want.x != 0 || want.y != 0 || want.z != 0) {
        normalize(want);
    }
    brain.stick = brain.stick + (want - brain.stick) * 0.2f;
    brain.punches = punch;
}

// the brain's pad. decomp: fight_cpu_update_pads
void think(World& world, const Stage& stage, int player) {
    if (world.fight.game == Game::two) {
        think2(world, stage, player);
        return;
    }
    Player& pad = world.players[player];
    Fighter& fighter = world.fight.fighters[player];
    pad.input = {};
    if (is_fighting(world, player)) {
        decide(world, stage, player);
    }
    const Brain& brain = fighter.brain;
    pad.input.stick_x = static_cast<std::int8_t>(std::clamp(60.0f * brain.stick.x, -60.0f, 60.0f));
    pad.input.stick_y = static_cast<std::int8_t>(std::clamp(-60.0f * brain.stick.z, -60.0f, 60.0f));
    // it mashes A until the glove is out, then holds it
    if (brain.punches && (fighter.glove.punching || (world.tick & 4) != 0)) {
        pad.input.held |= button_a;
    }
}
