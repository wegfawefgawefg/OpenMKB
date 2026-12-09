// The boxes that drop into the ring, and the gloves' power-ups inside them.
// decomp: mini_fight_2.c, mini_fight_5.c, mini_fight_8.c
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/step.hpp"

#include <algorithm>

static constexpr int box_life = 3600;      // on the ground
static constexpr int fall_apart_steps = 60;
static constexpr int break_steps = 15;
static constexpr float box_half = 0.87f;   // of a side
static constexpr int item_life = 480;
static constexpr float item_radius = 0.7071f;

// when (the part of the round left), where, and for how many players: bit n for n + 1 of them
struct BoxDrop {
    float when;
    std::uint8_t players;
    Angle turn;
    Vec3 pos;
};

// decomp: fightBoxDrops4, fightBoxDrops5, fightBoxDrops6
static constexpr BoxDrop jungle_drops[] = {
    {0.8333333f, 0xC, 0, {-4, 4, 0}}, {0.8333333f, 0xC, 0, {4, 6, 0}},   {0.8333333f, 0x2, 0, {-6, 4, 0}},
    {0.8333333f, 0x2, 0, {0, 6, 0}},  {0.8333333f, 0x2, 0, {6, 8, 0}},   {0.5f, 0xC, 0, {0, 4, -6}},
    {0.5f, 0xC, 0, {0, 6, 6}},        {0.5f, 0x2, 0, {0, 4, -6}},        {0.5f, 0x2, 0, {0, 6, 0}},
    {0.5f, 0x2, 0, {0, 8, 6}},        {0.25f, 0xC, 0, {-4, 4, 0}},       {0.25f, 0xC, 0, {4, 6, 0}},
    {0.25f, 0x2, 0, {-6, 4, 0}},      {0.25f, 0x2, 0, {0.01f, 6, 0.01f}}, {0.25f, 0x2, 0, {6, 8, 0}},
};
static constexpr BoxDrop ice_drops[] = {
    {0.8333333f, 0xC, 0, {0, 6, 0.4f}},           {0.8283333f, 0xC, 21845, {0, 9, -0.4f}},
    {0.8333333f, 0x2, 0, {0, 6, 0.2f}},           {0.8283333f, 0x2, 21845, {0.2f, 9, -0.1f}},
    {0.8233333f, 0x2, -21845, {-0.2f, 12, -0.1f}}, {0.5f, 0xC, 0, {-0.4f, 6, 0}},
    {0.495f, 0xC, -32768, {0.4f, 9, 0}},          {0.5f, 0x2, 0, {0, 6, -0.2f}},
    {0.495f, 0x2, 21845, {0.2f, 9, 0.1f}},        {0.49f, 0x2, -21845, {-0.2f, 12, 0.1f}},
    {0.25f, 0xC, 0, {0, 6, 0.4f}},                {0.245f, 0xC, -32768, {0, 9, -0.4f}},
    {0.25f, 0x2, 0, {0, 6, 0.2f}},                {0.245f, 0x2, 21845, {0.2f, 9, -0.1f}},
    {0.24f, 0x2, -21845, {-0.2f, 12, -0.1f}},
};
static constexpr BoxDrop ufo_drops[] = {
    {0.8333333f, 0xC, 8192, {4.5f, 4, 0}},    {0.8283333f, 0xC, -8192, {-4.5f, 4, 0}},
    {0.8333333f, 0x2, 0, {0, 4, 2}},          {0.8283333f, 0x2, 21845, {2, 4, -1}},
    {0.8233333f, 0x2, -21845, {-2, 4, -1}},   {0.5f, 0xC, 8192, {0, 4, 5}},
    {0.495f, 0xC, 8192, {0, 4, -5}},          {0.5f, 0x2, 0, {0, 4, -5}},
    {0.495f, 0x2, 21845, {5, 4, 2.5f}},       {0.49f, 0x2, -21845, {-5, 4, 2.5f}},
    {0.25f, 0xC, 8192, {5, 4, 0}},            {0.245f, 0xC, -8192, {-5, 4, 0}},
    {0.25f, 0x2, 0, {0, 4, 5}},               {0.245f, 0x2, 21845, {5, 4, -2.5f}},
    {0.24f, 0x2, -21845, {-5, 4, -2.5f}},
};

static int boxes_out(const World& world) {
    int count = 0;
    for (const FightBox& box : world.fight.boxes) {
        count += box.there;
    }
    return count;
}

static void add_box(World& world, Vec3 pos, Angle turn) {
    for (FightBox& box : world.fight.boxes) {
        if (!box.there) {
            box = {};
            box.there = 1;
            box.pos = box.prev_pos = pos;
            box.rot = {0, turn, 0};
            return;
        }
    }
}

// as the clock runs down, from the stage's list. decomp: fight_drop_boxes
void drop_boxes(World& world, const Stage& stage) {
    Fight& fight = world.fight;
    if (fight.phase != FightPhase::play && fight.phase != FightPhase::sudden) {
        return;
    }
    if (fight.game == Game::two && fight.stage != 0) {
        return; // decomp2: matchStages: only the jungle ring drops boxes; the other two have walls, panels
    }
    const int players = fighter_count(world);
    const bool crowd = players >= 4;
    struct List {
        const BoxDrop* drops;
        int count;
        int most;
    };
    const List lists[] = {{jungle_drops, static_cast<int>(std::size(jungle_drops)), 16},
                          {ice_drops, static_cast<int>(std::size(ice_drops)), crowd ? 3 : 4},
                          {ufo_drops, static_cast<int>(std::size(ufo_drops)), crowd ? 2 : 4}};
    const List& list = lists[fight.stage % fight_stages];
    // eight is as four, and one as two: the original had two to four
    const int mask = 1 << (std::clamp(players, 2, 4) - 1);
    const float left = static_cast<float>(fight.clock) / static_cast<float>(std::max(fight.clock_start, 1));
    for (; fight.drop < list.count && list.drops[fight.drop].when > left; ++fight.drop) {
        const BoxDrop& drop = list.drops[fight.drop];
        if ((drop.players & mask) && boxes_out(world) < list.most && fight.phase == FightPhase::play) {
            add_box(world, drop.pos, drop.turn);
        }
    }
    // sudden death: between two starts now and then. Game 2's floor falls instead (fight_stage_set(6))
    if (fight.phase == FightPhase::sudden && fight.game != Game::two && (world.tick & 0x1FF) == 0 && boxes_out(world) < list.most) {
        const int a = std::min(static_cast<int>(random_part(world) * 4), 3);
        const int b = (a + 1 + std::min(static_cast<int>(random_part(world) * 3), 2)) % 4;
        const Vec3 one = fight_start(stage, a), two = fight_start(stage, b);
        const Vec3 pos = {0.5f * (one.x + two.x) + random_part(world) - 0.5f, 6 + 0.5f * (one.y + two.y),
                          0.5f * (one.z + two.z) + random_part(world) - 0.5f};
        add_box(world, pos, to_angle(random_part(world) * 32767));
    }
}

// what the broken box leaves, thrown to whoever broke it if there is no floor. decomp: fight_box_drop_item
static void drop_item(World& world, const Stage& stage, const FightBox& box) {
    for (FightItem& item : world.fight.items) {
        if (item.there) {
            continue;
        }
        item = {};
        item.there = 1;
        // decomp2: fight_random_item
        item.kind = world.fight.game == Game::two ? random_fight_item(world)
                                                  : static_cast<FightItemKind>(std::min(static_cast<int>(random_part(world) * 3), 2));
        item.pos = item.prev_pos = box.pos;
        item.vel = {0, 1 / 12.0f, 0};
        item.left = item_life;
        if (!find_floor(world, stage, item.pos).hit) {
            const Vec3 to = box.last_hitter > 0 ? world.balls[box.last_hitter - 1].pos : Vec3{0, 0, 0};
            Vec3 way = with_length({to.x - item.pos.x, 0, to.z - item.pos.z}, 1 / 12.0f);
            if (to.y > item.pos.y) {
                way.y = (to.y - item.pos.y) / 30;
            }
            item.vel = item.vel + way;
        }
        return;
    }
}

static void fall_apart(World& world, FightBox& box, int steps, FightCue cue) {
    if (box.gone_steps == 0) {
        box.gone_steps = static_cast<std::uint16_t>(steps);
        add_fight_cue(world, cue, 0, box.pos);
    }
}

// how far below its middle the lowest corner is
static float depth_below(const FightBox& box) {
    Mtx turn = identity();
    rotate_y(turn, box.rot.y);
    rotate_x(turn, box.rot.x);
    rotate_z(turn, box.rot.z);
    float most = 0;
    for (int i = 0; i < 8; ++i) {
        const Vec3 corner = {i & 1 ? 1.0f : -1.0f, i & 2 ? 1.0f : -1.0f, i & 4 ? 1.0f : -1.0f};
        most = std::max(most, -transform_vector(turn, corner).y);
    }
    return std::max(most * box_half, box_half);
}

// decomp: fight_box_main
void step_boxes(World& world, const Stage& stage) {
    for (FightBox& box : world.fight.boxes) {
        if (!box.there) {
            continue;
        }
        box.steps += box.steps < 0xFFFF;
        if (box.gone_steps > 0 && --box.gone_steps == 0) {
            box.there = 0;
            continue;
        }
        if (box.steps > box_life && box.on_ground) {
            fall_apart(world, box, fall_apart_steps, FightCue::box_gone);
        }
        box.spin = {to_angle(box.spin.x * 0.97f), to_angle(box.spin.y * 0.97f), to_angle(box.spin.z * 0.97f)};
        box.rot = {static_cast<Angle>(box.rot.x + box.spin.x), static_cast<Angle>(box.rot.y + box.spin.y),
                   static_cast<Angle>(box.rot.z + box.spin.z)};
        box.prev_pos = box.pos;
        box.vel.y -= 0.012f;
        box.vel = box.vel * 0.97f;
        box.pos = box.pos + box.vel;
        BallBody body = {};
        body.pos = box.pos;
        body.prev_pos = box.prev_pos;
        body.vel = box.vel;
        body.radius = depth_below(box);
        body.bounce = 0.5f;
        body.friction = 0.1f;
        body.game = world.fight.game;
        collide_stage(world, stage, body);
        box.on_ground = body.touched;
        if (body.touched) {
            if (!box.landed) {
                box.landed = 1;
                add_fight_cue(world, FightCue::box_land, 0, box.pos);
            }
            box.pos = body.pos;
            box.vel = body.vel;
            // it settles flat
            box.spin = {to_angle(box.spin.x * 0.9f - box.rot.x * 0.05f), to_angle(box.spin.y * 0.9f),
                        to_angle(box.spin.z * 0.9f - box.rot.z * 0.05f)};
        }
        if (box.pos.y < stage.fall_out_y && box.gone_steps == 0) {
            drop_item(world, stage, box);
            fall_apart(world, box, 120, FightCue::box_gone);
        }
        for (std::uint8_t& wait : box.ball_wait) {
            wait -= wait > 0;
        }
        for (std::uint8_t& wait : box.box_wait) {
            wait -= wait > 0;
        }
    }
}

static bool solid(const FightBox& box) {
    return box.there && box.gone_steps == 0;
}

static void kick_spin(World& world, FightBox& box, float hard) {
    const float by = std::min(hard, 0.3f) * 8192;
    box.spin.x = to_angle(box.spin.x + (random_part(world) - 0.5f) * by);
    box.spin.y = to_angle(box.spin.y + (random_part(world) - 0.5f) * by);
    box.spin.z = to_angle(box.spin.z + (random_part(world) - 0.5f) * by);
}

// decomp: fight_collide_boxes
void collide_boxes(World& world) {
    auto& boxes = world.fight.boxes;
    for (int a = 0; a < max_boxes; ++a) {
        for (int b = a + 1; b < max_boxes; ++b) {
            FightBox& one = boxes[a];
            FightBox& two = boxes[b];
            if (!solid(one) || !solid(two)) {
                continue;
            }
            Vec3 to1 = one.pos, to2 = two.pos;
            if (!stop_where_they_touch(one.prev_pos, to1, two.prev_pos, to2, box_radius, box_radius)) {
                continue;
            }
            if (one.box_wait[b] > 0) {
                const Vec3 away = one.pos - two.pos;
                if (length(away) < 2 * box_radius) {
                    one.pos = two.pos + with_length(away, 2 * box_radius);
                }
                continue;
            }
            one.pos = to1;
            two.pos = to2;
            Vec3 normal = one.pos - two.pos;
            normalize(normal);
            kick_spin(world, one, length(one.vel - two.vel));
            kick_spin(world, two, length(one.vel - two.vel));
            bounce_apart(normal, one.vel, two.vel, 1, 1);
            one.box_wait[b] = 8;
        }
    }
}

// a ball rolling into a box. decomp: fight_box_coli
void push_boxes(World& world, int player) {
    if (!is_fighting(world, player)) {
        return;
    }
    Ball& ball = world.balls[player];
    for (FightBox& box : world.fight.boxes) {
        if (!solid(box)) {
            continue;
        }
        Vec3 ball_to = ball.pos, box_to = box.pos;
        if (!stop_where_they_touch(ball.prev_pos, ball_to, box.prev_pos, box_to, ball_radius, box_radius)) {
            continue;
        }
        if (box.ball_wait[player] > 0) {
            const Vec3 away = box.pos - ball.pos;
            if (length(away) < ball_radius + box_radius) {
                box.pos = ball.pos + with_length(away, ball_radius + box_radius);
            }
            continue;
        }
        box.pos = box_to;
        ball.pos = ball_to;
        Vec3 normal = ball.pos - box.pos;
        normalize(normal);
        const float hard = std::fabs(dot_fused(normal, box.vel - ball.vel));
        if (hard > 0.05f) {
            add_fight_cue(world, FightCue::box_bump, player, ball.pos, std::min(static_cast<int>(hard / 0.2f), 2));
        }
        kick_spin(world, box, hard);
        bounce_apart(normal, box.vel, ball.vel, 1, 1);
        box.ball_wait[player] = 4;
    }
}

// a glove against the boxes: pushed by one at rest, cracked by a punch, broken by two.
// decomp: fight_glove_hit_boxes, fight_box_punch
void punch_boxes(World& world, const Stage& stage, int player) {
    Fighter& fighter = world.fight.fighters[player];
    Glove& glove = fighter.glove;
    if (fighter.state != FighterState::play) {
        return;
    }
    const float radius = glove_radius(glove);
    const int kind = glove.size > 0 ? 1 : glove.reach > 0 ? 2 : 0;
    for (int i = 0; i < max_boxes; ++i) {
        FightBox& box = world.fight.boxes[i];
        if (!solid(box)) {
            continue;
        }
        Vec3 glove_to = glove.pos, box_to = box.pos;
        if (!stop_where_they_touch(glove.prev_pos, glove_to, box.prev_pos, box_to, radius, box_radius)) {
            continue;
        }
        if (!glove.punching || glove.box_wait[i] > 0) {
            const Vec3 away = glove.pos - box.pos;
            if (length(away) < radius + box_radius) {
                glove.pos = box.pos + with_length(away, radius + box_radius);
            }
            continue;
        }
        glove.pos = glove_to;
        box.pos = box_to;
        box.last_hitter = static_cast<std::uint8_t>(player + 1);
        box.hits += 1;
        Vec3 normal = glove.pos - box.pos;
        normalize(normal);
        kick_spin(world, box, length(glove.vel - box.vel) * 2);
        bounce_apart(normal, glove.vel, box.vel, 1, 6);
        glove.box_wait[i] = 30;
        add_fight_cue(world, FightCue::thump, player, glove.pos, kind);
        if (box.hits > 1) {
            drop_item(world, stage, box);
            fall_apart(world, box, break_steps, FightCue::box_break);
        } else {
            add_fight_cue(world, FightCue::box_crack, player, box.pos);
        }
    }
}

static void give(World& world, int player, FightItemKind kind) {
    Glove& glove = world.fight.fighters[player].glove;
    if (world.fight.game == Game::two) {
        give_glove_item2(world, player, kind);
        return;
    }
    switch (kind) {
    case FightItemKind::big:
        glove.size = static_cast<std::uint8_t>(std::min(glove.size + 1, 16));
        glove.power_wait = 15;
        break;
    case FightItemKind::reach:
        glove.reach = static_cast<std::uint8_t>(std::min(glove.reach + 1, 16));
        break;
    case FightItemKind::spin:
    case FightItemKind::metal:
        glove.spin_left = 600;
        break;
    }
}

// they float up, bob, and go after a while. decomp: fight_glove_item_main, fight_glove_item_collect
void step_fight_items(World& world, const Stage& stage) {
    for (FightItem& item : world.fight.items) {
        if (!item.there) {
            continue;
        }
        if (--item.left == 0) {
            item.there = 0;
            continue;
        }
        item.prev_pos = item.pos;
        if (world.fight.game == Game::two) {
            // decomp2: fight_glove_item_init, fight_glove_item_main: from the card's own size to
            // full in 39 steps, so it flashes white only a moment
            const int left = 39 - (item_life - 1 - item.left);
            item.radius = item.radius < item_radius ? item_radius : item.radius;
            item.radius = left > 1 && item.radius < 1 ? item.radius + (1 - item.radius) / static_cast<float>(left) : 1.0f;
        } else {
            item.radius = std::min(item.radius + 0.011111111f, 1.0f);
        }
        if (item.radius >= 1) {
            item.vel = {item.vel.x * 0.92f, item.vel.y * 0.98f - 0.008f, item.vel.z * 0.92f};
            const FloorHit floor = find_floor(world, stage, item.pos);
            if (floor.hit) {
                const float want = 0.25f + (1 + floor.pos.y) - item.pos.y;
                if (item.vel.y < want) {
                    item.vel.y += 0.4f * (want - item.vel.y);
                }
            }
        }
        item.pos = item.pos + item.vel;
        if (item.radius < 1) {
            continue;
        }
        for (int i = 0; i < max_players; ++i) {
            if (!is_fighting(world, i)) {
                continue;
            }
            const Ball& ball = world.balls[i];
            Vec3 ball_to = ball.pos, item_to = item.pos;
            if (stop_where_they_touch(ball.prev_pos, ball_to, item.prev_pos, item_to, ball_radius,
                                      item_radius * item.radius)) {
                give(world, i, item.kind);
                add_fight_cue(world, FightCue::item, i, item.pos, static_cast<int>(item.kind));
                item.there = 0;
                break;
            }
        }
    }
}
