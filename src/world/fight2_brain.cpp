// Game 2's computer fighters: 36 numbers rolled in ranges and bred between rounds, and three states:
// attack, run back to the middle, and charge a punch. It punches with the C stick at its target.
// decomp2: mini_fight_13.c
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/step.hpp"
#include "world/target.hpp"

#include <algorithm>

// what each number is for, in the original's order. decomp2: struct FightCpuParams
enum : int {
    engage_dist,    // fight a target this much farther from the middle than it is...
    retreat_dist,   // ...and run when it is more than this
    spin_range,     // spinning: punch with anything nearer than this times the reach
    charge_near,    // charge only with nobody nearer than this times the reach...
    charge_far,     // ...and the target at most this much farther
    release_chance, // of letting a charged punch go, at level 0 (at 4 it is 1), per 24 steps
    charge_approach, // while charging: closes in from this times the reach
    charge_wait,    // steps before charging again
    counter_chance, // of a charged punch at one who charges or lets one go, a step
    own_lead,       // steps of its own speed taken off when chasing
    target_lead,    // steps of the target's added
    edge_ahead,
    aim_own_lead,
    aim_target_lead,
    attack_brake,
    brake, // steering while running
    dodge,
    dodge_dist,
    dodge_side,
    middle,
    look_ahead, // steps ahead it checks for ground
    edge,
    edge_ahead_run,
    punch_ahead, // no ground this many steps ahead: punch (a punch brakes)
    item,
    item_dist,
    target_rank, // picking a target
    target_rank_end, // target_rank's scale at the end of the round (1 at the start)
    target_dist,
    target_ko,
    target_credit,
    target_box,
    unused, // rolled and bred, never read
    target_charging,
    target_charging_dist,
    punch_time, // seconds
};

// where each starts, and which end breeding can't push it past. decomp2: cpuParamRanges
struct Range {
    float most, least;
    std::uint8_t keep; // 1: not past most, 2: not past least
};
static constexpr Range ranges[brain_numbers] = {
    {1.0f, -1.0f, 0},        {7.27f, 3.27f, 0},         {1.75f, 0.75f, 0},       {2.8f, 1.2f, 0},
    {7.0f, 3.0f, 0},         {0.0f, -2.0f, 0},          {2.8f, 1.2f, 0},         {1260.0f, 540.0f, 2},
    {0.11666667f, 0.050000004f, 2}, {4.2f, 1.8000001f, 2}, {9.24f, 3.96f, 2},    {0.56f, 0.24000001f, 2},
    {16.8f, 7.2000003f, 2},  {31.08f, 13.320001f, 2},   {0.35f, 0.15f, 2},       {1.26f, 0.54f, 2},
    {0.7f, 0.3f, 0},         {0.093333334f, 0.040000003f, 2}, {-2.8f, -1.2f, 2}, {0.022540001f, 0.009660001f, 2},
    {33.6f, 14.400001f, 2},  {73.64f, 31.56f, 2},       {2.9399998f, 1.26f, 2},  {21.0f, 9.0f, 2},
    {7.994f, 3.426f, 2},     {16.8f, 7.2000003f, 2},    {1.5120001f, 0.64800006f, 2}, {5.124f, 2.196f, 2},
    {3.066f, 1.3140001f, 2}, {1.26f, 0.54f, 2},         {10.429999f, 4.4700003f, 2}, {168.0f, 72.0f, 2},
    {2.1f, 0.90000004f, 2},  {16.8f, 7.2000003f, 2},    {2.1f, 0.90000004f, 2},  {0.35f, 0.15f, 2},
};

static constexpr float blt_range = 2.0f;   // fightBltRange
static constexpr float credit_steps = 90;  // 60 x KILL DECIDE SEC
static constexpr int longest_charge_wait = 126;

// decomp2: fight_cpu_roll_personality
void new_brain2(World& world, int player) {
    Brain& brain = world.fight.fighters[player].brain;
    brain = {};
    for (int i = 0; i < brain_numbers; ++i) {
        const float size = ranges[i].most - ranges[i].least;
        const float r = random_part(world);
        brain.factors[i] = size * (r - 0.5f) * random_part(world);
        brain.numbers[i] = ranges[i].least + size * r;
    }
}

// the best placed go on half as far the way they last went; the others go halfway to the best ones'
// average, and their step is what that did, in part. decomp2: fight_cpu_breed
void breed_brains2(World& world) {
    auto& fighters = world.fight.fighters;
    int best = 4;
    int computers = 0;
    for (const Fighter& fighter : fighters) {
        if (!fighter.in || !fighter.computer) {
            continue;
        }
        computers += 1;
        best = std::min<int>(best, fighter.rank);
        if (best == 0) {
            break; // the original stops counting here
        }
    }
    if (best > 3) {
        return;
    }
    std::array<float, brain_numbers> average = {};
    int count = 0;
    for (const Fighter& fighter : fighters) {
        if (fighter.in && fighter.computer && fighter.rank == best) {
            count += 1;
            for (int i = 0; i < brain_numbers; ++i) {
                average[i] += fighter.brain.numbers[i];
            }
        }
    }
    const float share = 1.0f / static_cast<float>(count);
    for (float& number : average) {
        number *= share;
    }
    if (computers == 1 && best != 0) {
        best -= 1;
    }
    for (Fighter& fighter : fighters) {
        if (!fighter.in || !fighter.computer) {
            continue;
        }
        Brain& brain = fighter.brain;
        const auto old = brain.numbers;
        for (int i = 0; i < brain_numbers; ++i) {
            if (fighter.rank == best) {
                brain.factors[i] *= 0.5f;
                brain.numbers[i] += brain.factors[i];
            } else {
                const float before = brain.numbers[i];
                brain.numbers[i] = 0.5f * (average[i] + brain.numbers[i]);
                brain.factors[i] = 0.5f * (brain.factors[i] + (before - brain.numbers[i]) * random_part(world));
            }
        }
        for (int i = 0; i < brain_numbers; ++i) {
            float& number = brain.numbers[i];
            for (const int end : {1, 2}) {
                if ((ranges[i].keep & end) == 0) {
                    continue;
                }
                const float limit = end == 1 ? ranges[i].most : ranges[i].least;
                if ((old[i] > limit && number < limit) || (old[i] < limit && number > limit)) {
                    number = limit;
                }
            }
        }
    }
}

// the opponent or box with the best score. decomp2: fight_cpu_pick_target
static void pick_target2(World& world, int player) {
    Fight& fight = world.fight;
    const Fighter& me = fight.fighters[player];
    Brain& brain = fight.fighters[player].brain;
    const auto& n = brain.numbers;
    const Ball& ball = world.balls[player];
    float best = -10000;
    brain.target = brain.target_vel = {};
    brain.target_radius = 0;
    brain.nearest = 10000;
    brain.target_flags = 0;
    const float left = static_cast<float>(fight.clock) / static_cast<float>(std::max(fight.clock_start, 1));
    const float ramp = n[target_rank_end] + (1 - n[target_rank_end]) * left;
    for (int i = 0; i < max_players; ++i) {
        const Fighter& other = fight.fighters[i];
        if (i == player || !is_fighting(world, i) || other.invincible > 0) {
            continue;
        }
        const Ball& them = world.balls[i];
        const Glove& glove = other.glove;
        float score = n[target_rank] * static_cast<float>(1 << std::max(0, 4 - other.rank)) * ramp;
        if (other.wins > me.wins) {
            score += n[target_ko] * static_cast<float>(1 << std::min(other.wins - me.wins, 8));
        }
        const float apart = distance(ball.pos, them.pos);
        brain.nearest = std::min(brain.nearest, apart - ball_radius);
        score *= 1 / (1 + apart * (1 / n[target_dist]));
        if (other.credit[player] != 0) {
            score *= 1 + static_cast<float>(other.credit[player]) * ((n[target_credit] - 1) / credit_steps);
        }
        if (glove.charging) {
            score += n[target_charging] * (1 / (1 + apart * (1 / n[target_charging_dist])));
        }
        if (score > best) {
            best = score;
            brain.target = them.pos;
            brain.target_vel = them.vel;
            brain.target_radius = ball_radius;
            brain.target_flags = static_cast<std::uint8_t>((glove.punching ? 1 : 0) | (glove.charging ? 2 : 0) |
                                                           (glove.state == GloveState::windup ? 4 : 0));
        }
    }
    for (int i = 0; i < max_boxes; ++i) {
        const FightBox& box = fight.boxes[i];
        if (!box.there || box.gone_steps > 0 || me.glove.box_wait[i] > 0) {
            continue;
        }
        const float apart = distance(ball.pos, box.pos);
        brain.nearest = std::min(brain.nearest, apart - box_radius);
        const float score = n[target_box] * (1 / (1 + apart * (1 / n[target_dist])));
        if (score > best) {
            best = score;
            brain.target = box.pos;
            brain.target_vel = box.vel;
            brain.target_radius = box_radius;
            brain.target_flags = 0;
        }
    }
}

static Vec3 flat(Vec3 v) {
    return {v.x, 0, v.z};
}

// the ground a look ahead, from where it is going
static bool ground_ahead(const World& world, const Stage& stage, const Ball& ball, float ahead, float steps) {
    return floor_ahead(world, stage, ahead_of(ball, ahead) + ball.pos + ball.vel * steps);
}

// toward the target, allowing for both speeds
static Vec3 chase(const Ball& ball, const Brain& brain) {
    const auto& n = brain.numbers;
    const Vec3 to = flat(brain.target - ball.pos);
    Vec3 way = to;
    normalize(way);
    Vec3 rel = flat(brain.target_vel * n[target_lead] - ball.vel * n[own_lead]);
    const float along = dot_fused(rel, way);
    if (along < 0) {
        rel = rel + way * (along * -0.8f);
    }
    return to - rel;
}

// toward the items it is coming up on
static Vec3 item_pull(const World& world, const Ball& ball, const Brain& brain) {
    Vec3 pull = {};
    for (const FightItem& thing : world.fight.items) {
        if (!thing.there) {
            continue;
        }
        Vec3 to = thing.pos - ball.pos;
        const float apart = normalize(to);
        if (apart < ball_radius + thing.radius) {
            continue;
        }
        const float closing = dot_fused(to, ball.vel - thing.vel);
        if (closing <= 0) {
            continue;
        }
        pull = pull + to * (1 / (apart / (closing * brain.numbers[item_dist]) + 1));
    }
    return pull * brain.numbers[item];
}

// decomp2: cpu_attack_check, cpu_run_check, cpu_charge_check
static void check(World& world, const Stage& stage, int player) {
    const Fighter& fighter = world.fight.fighters[player];
    Brain& brain = world.fight.fighters[player].brain;
    const auto& n = brain.numbers;
    const Ball& ball = world.balls[player];
    const Glove& glove = fighter.glove;
    switch (brain.state) {
    case BrainState::attack:
        if (!ball.on_ground || length(brain.target) - length(ball.pos) > n[retreat_dist] ||
            !ground_ahead(world, stage, ball, n[edge_ahead], n[look_ahead])) {
            brain.state = BrainState::run;
        }
        break;
    case BrainState::run:
        brain.hold = 0;
        if (length(brain.target) - length(ball.pos) > n[engage_dist]) {
            brain.state = BrainState::attack;
            if (brain.charge_wait <= 0) {
                const float apart = distance(brain.target, ball.pos);
                const float reach = n[charge_near] * glove_reach(glove);
                if (brain.nearest > reach && apart < reach + n[charge_far]) {
                    brain.state = BrainState::charge;
                }
            }
        }
        break;
    case BrainState::charge:
        if (!glove.charging && glove.state != GloveState::windup) {
            brain.state = BrainState::run;
        }
        if (glove.charge_level > 0 && !ground_ahead(world, stage, ball, n[edge_ahead], n[look_ahead])) {
            brain.state = BrainState::run;
        }
        break;
    }
}

// chase, go for items, punch when the glove would sweep the target. decomp2: cpu_attack
static Vec3 attack(World& world, int player) {
    Fighter& fighter = world.fight.fighters[player];
    Brain& brain = fighter.brain;
    const auto& n = brain.numbers;
    const Ball& ball = world.balls[player];
    const Glove& glove = fighter.glove;
    Vec3 aim = flat(brain.target - ball.pos);
    normalize(aim);
    const float reach = glove_reach(glove);
    Vec3 sweep = glove.punching ? with_length(glove.aim, reach) + ball.pos + ball.vel * n[aim_own_lead]
                                : with_length(aim, reach) + ball.pos;
    Vec3 there = brain.target + brain.target_vel * n[aim_target_lead];
    const auto hold = static_cast<std::uint8_t>(std::clamp(60 * n[punch_time], 0.0f, 255.0f));
    if (stop_where_they_touch(glove.pos, sweep, brain.target, there, glove_radius(glove), brain.target_radius)) {
        brain.hold = hold;
    }
    if (glove.spin_left > 0 && brain.nearest < n[spin_range] * (glove_radius(glove) + reach)) {
        brain.hold = hold;
    }
    Vec3 want = chase(ball, brain);
    want = want + flat(-ball.vel) * n[attack_brake];
    want = want + item_pull(world, ball, brain);
    brain.punches = brain.hold > 0;
    if (brain.hold > 0) {
        brain.hold -= 1;
    }
    brain.aim = aim;
    brain.charges = 0;
    return want;
}

// back to the middle, away from the edge and from those coming at it. decomp2: cpu_run
static Vec3 run(World& world, const Stage& stage, int player) {
    Brain& brain = world.fight.fighters[player].brain;
    const auto& n = brain.numbers;
    const Ball& ball = world.balls[player];
    Vec3 want = flat(-ball.vel) * n[brake];
    want = want + flat(-ball.pos) * n[middle];
    brain.punches = 0;
    if (!ground_ahead(world, stage, ball, n[edge_ahead_run], n[look_ahead])) {
        want = want + with_length(flat(-ball.pos), 0.01f + length(ball.vel)) * n[edge];
        if (!ground_ahead(world, stage, ball, n[edge_ahead_run], n[punch_ahead]) && ball.on_ground) {
            brain.punches = 1; // a punch brakes
        }
    }
    Vec3 dodges = {};
    for (int i = 0; i < max_players; ++i) {
        if (i == player || !world.balls[i].used || !world.fight.fighters[i].in) {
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
        speed /= n[dodge_dist] * apart;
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
    want = want + item_pull(world, ball, brain);
    brain.aim = {};
    brain.charges = 0;
    return want;
}

// hold B, close in, turn the glove to the target, let go when near, by chance, or late. decomp2: cpu_charge
static Vec3 charge(World& world, int player) {
    Fight& fight = world.fight;
    Brain& brain = fight.fighters[player].brain;
    const auto& n = brain.numbers;
    const Ball& ball = world.balls[player];
    const Glove& glove = fight.fighters[player].glove;
    const float reach = ball_radius + glove_reach(glove) + glove_radius(glove);
    const Vec3 to = flat(brain.target - ball.pos);
    const float apart = length(to);
    Vec3 way = to;
    normalize(way);
    bool punch = false;
    Vec3 aim = {};
    if (glove.charging && glove.charge_level > 0) {
        bool go = apart < blt_range * n[charge_near];
        if (!go && apart < reach) {
            if ((brain.target_flags & 6) != 0 && random_part(world) < n[counter_chance]) {
                go = true;
            } else {
                const float level = static_cast<float>(glove.charge_level);
                const float chance = (n[release_chance] + level * (1 - n[release_chance]) / 4) * 0.041666668f;
                go = glove.charge_steps > longest_charge_wait || random_part(world) < chance;
            }
        }
        if (go) {
            punch = true;
            aim = way;
        }
    }
    if (glove.state == GloveState::windup) {
        punch = true;
        aim = way;
    }
    Vec3 want = {};
    if (apart > reach * n[charge_approach]) {
        want = want + chase(ball, brain);
    }
    // the glove points away from the target: steer to turn it
    const float turn = -0.5f * (dot_fused(glove.aim, way) - 1) - 0.1f;
    if (turn > 0) {
        want = want + to * turn;
    }
    brain.aim = aim;
    brain.punches = punch;
    brain.charges = 1;

    // the original means the wait to shrink with how far behind it is; it uses the leader's wins
    float wait = n[charge_wait] * (0.5f + 0.5f * random_part(world));
    int top = 0;
    for (int i = 0; i < max_players; ++i) {
        if (i != player && fight.fighters[i].in && top < fight.fighters[i].wins) {
            top = fight.fighters[i].wins;
        }
    }
    if (fight.fighters[player].wins < top) {
        wait *= 1 - 0.5f * static_cast<float>(top);
    }
    brain.charge_wait = static_cast<std::int32_t>(std::clamp(wait, -100000.0f, 100000.0f));
    return want;
}

// decomp2: fight_cpu_think
static void decide2(World& world, const Stage& stage, int player) {
    Fight& fight = world.fight;
    Brain& brain = fight.fighters[player].brain;
    if (fight.phase == FightPhase::round_end || fight.phase == FightPhase::results) {
        brain.stick = brain.aim = {};
        brain.punches = brain.charges = 0;
        return;
    }
    if (brain.charge_wait > 0) {
        brain.charge_wait -= 1;
    }
    pick_target2(world, player);
    check(world, stage, player);
    Vec3 want = {};
    switch (brain.state) {
    case BrainState::attack:
        want = attack(world, player);
        break;
    case BrainState::run:
        want = run(world, stage, player);
        break;
    case BrainState::charge:
        want = charge(world, player);
        break;
    }
    if (want.x != 0 || want.y != 0 || want.z != 0) {
        normalize(want);
    }
    brain.stick = brain.stick + (want - brain.stick) * 0.2f;
}

// the brain's pad: the stick, the C stick at its aim (or A every other four steps), B to charge.
// decomp2: fight_cpu_update_pads
void think2(World& world, const Stage& stage, int player) {
    Player& pad = world.players[player];
    const Fighter& fighter = world.fight.fighters[player];
    pad.input = {};
    if (is_fighting(world, player)) {
        decide2(world, stage, player);
    }
    const Brain& brain = fighter.brain;
    pad.input.stick_x = static_cast<std::int8_t>(std::clamp(60.0f * brain.stick.x, -60.0f, 60.0f));
    pad.input.stick_y = static_cast<std::int8_t>(std::clamp(-60.0f * brain.stick.z, -60.0f, 60.0f));
    if (brain.punches) {
        if (brain.aim.x != 0 || brain.aim.y != 0 || brain.aim.z != 0) {
            // ours: the C stick in the world's way, as the computer's stick is (fight2_glove.cpp)
            pad.input.c_x = static_cast<std::int8_t>(std::clamp(60.0f * brain.aim.x, -60.0f, 60.0f));
            pad.input.c_y = static_cast<std::int8_t>(std::clamp(-60.0f * brain.aim.z, -60.0f, 60.0f));
        } else if (fighter.glove.punching || (world.tick & 4) != 0) {
            pad.input.held |= button_a;
        }
    }
    if (brain.charges) {
        pad.input.held |= button_b;
    }
}
