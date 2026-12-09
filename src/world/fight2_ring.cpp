// Game 2's rings and what moves in them: ring 2's three walls, ring 3's twelve sinking panels, and
// in every sudden death the floor coming apart from the rim in. decomp2: mini_fight_5.c, mini_fight_14.c
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/step.hpp"

#include <algorithm>

static_assert(ring_blocks == max_groups - 1);

static constexpr float panel_up = 0.1f;
static constexpr float panel_down = 3.3f;
static constexpr float late_walls = 0.13333334f; // of the round left: they all fall

enum PanelMode : std::uint8_t { panels_up, panels_down, panels_items, panels_turns, panels_wave };

// once the part of the round left is below `when`, on to `mode`. decomp2: panelSteps
struct PanelStep {
    float when;
    PanelMode mode;
};
static constexpr PanelStep panel_steps[] = {
    {1.0f, panels_up},           {0.95f, panels_turns},  {0.53333336f, panels_items}, {0.5f, panels_down},
    {0.46666667f, panels_wave},  {0.09166667f, panels_items}, {0.058333334f, panels_down}, {-1.0f, panels_down},
};

enum BlockState : std::uint8_t { block_start, block_rest, block_loose, block_fall };

static float left_of_round(const Fight& fight) {
    return static_cast<float>(fight.clock) / static_cast<float>(std::max(fight.clock_start, 1));
}

int ring_group_flags(const Stage& stage, int group) {
    if (group < 0 || group >= static_cast<int>(stage.groups.size())) {
        return 0;
    }
    const int id = stage.groups[static_cast<std::size_t>(group)].id;
    switch (stage.id) {
    case 144:
    case 146:
        return id == 0 ? 1 : 2;
    case 145:
    case 147:
        return id == 2 ? 2 : id == 1 ? 1 : 0;
    case 143:
    case 148:
        return id == 0 ? 1 : id == 2 ? 2 : 0;
    default:
        return 1;
    }
}

// size never comes out; spin is likelier as time runs out. decomp2: fight_random_item
FightItemKind random_fight_item(World& world) {
    const float elapsed = 1.0f - left_of_round(world.fight);
    const float weights[4] = {0.0f, 2.0f, 2.0f * elapsed, 2.0f};
    float total = 0;
    for (const float weight : weights) {
        total += weight;
    }
    const float pick = total * random_part(world);
    total = 0;
    int i = 0;
    for (; i < 3; ++i) {
        if (pick < weights[i] + total) {
            break;
        }
        total += weights[i];
    }
    return static_cast<FightItemKind>(i);
}

void throw_fight_item(World& world, const Stage& stage, Vec3 pos, Vec3 vel, FightItemKind kind) {
    (void)stage;
    for (FightItem& item : world.fight.items) {
        if (item.there) {
            continue;
        }
        item = {};
        item.there = 1;
        item.kind = kind;
        item.pos = item.prev_pos = pos;
        item.vel = vel;
        item.left = 480;
        return;
    }
}

// up a 12th, and toward the middle, as the original throws them
static void throw_to_middle(World& world, const Stage& stage, Vec3 pos, float up, float across) {
    Vec3 way = with_length({-pos.x, 0, -pos.z}, across);
    if (0 > pos.y) {
        way.y = -pos.y / 30.0f;
    }
    throw_fight_item(world, stage, pos, Vec3{0, up, 0} + way, random_fight_item(world));
}

static Mtx wall_base(int wall) {
    Mtx m = identity();
    rotate_y(m, (wall + 1) << 14);
    translate(m, {0, 0, -10});
    return m;
}

static Mtx wall_mtx(int wall, Vec3 dir) {
    Mtx m = wall_base(wall);
    rotate_x(m, arc_tangent(dir.z, dir.y));
    return m;
}

// decomp2: fight_stage5_init's base
static Mtx panel_base(int group) {
    Mtx m = identity();
    rotate_y(m, (group << 16) / ring_panels + 0xAAA);
    translate(m, {0, 0, -10.0f * sine(0x4AAA)});
    rotate_x(m, 0x4000);
    return m;
}

static void start_walls(World& world) {
    FightRing& ring = world.fight.ring;
    static constexpr int lives[4] = {0, 25, 28, 32}; // decomp2: wallLife, by players
    const int life = lives[std::clamp(fighter_count(world), 1, 4) - 1];
    ring.standing = 1;
    for (RingWall& wall : ring.walls) {
        wall = {};
        wall.flags = 3;
        wall.life = static_cast<std::int16_t>(life);
        Mtx turn = identity();
        rotate_x(turn, static_cast<int>(1024.0f * (random_part(world) - 0.5f)));
        wall.dir = transform_vector(turn, {0, 0, -1});
        normalize(wall.dir);
        wall.mul = {1, 1, 1};
    }
}

static void start_panels(World& world, const Stage& stage) {
    FightRing& ring = world.fight.ring;
    ring.panel_mode = panels_down;
    ring.panel_step = 0;
    ring.panel_steps = 0;
    ring.panel_phase = 0;
    int count = 0;
    for (int i = 0; i < static_cast<int>(stage.groups.size()) && count < ring_panels; ++i) {
        if ((ring_group_flags(stage, i) & 2) == 0) {
            continue;
        }
        RingPanel& panel = ring.panels[static_cast<std::size_t>(count)];
        panel = {};
        panel.id = static_cast<std::uint8_t>(count);
        panel.group = static_cast<std::uint8_t>(i);
        panel.swings = 1;
        panel.swing = -28672.0f * random_part(world);
        panel.upright = 1;
        count += 1;
    }
}

// each piece of the floor goes in its turn: the rim first, round in a spiral. decomp2: fight_stage6_init
static void start_falling(World& world, const Stage& stage) {
    FightRing& ring = world.fight.ring;
    const int count = std::min(static_cast<int>(stage.groups.size()) - 1, ring_blocks);
    Vec3 middles[ring_blocks];
    float far[ring_blocks];
    float furthest = 0;
    for (int i = 0; i < count; ++i) {
        RingBlock& block = ring.blocks[static_cast<std::size_t>(i)];
        const AnimGroup& group = stage.groups[static_cast<std::size_t>(i + 1)];
        const GroupPose& pose = world.groups[static_cast<std::size_t>(i + 1)];
        block = {};
        block.state = block_start;
        block.centre = group.has_bounds ? group.bounds_centre : Vec3{0, 0, 0};
        block.radius = group.has_bounds && group.bounds_radius > 0 ? group.bounds_radius : 1.0f;
        block.pos = transform_point(pose.transform, block.centre);
        block.rot = to_angles(pose.transform);
        block.prev_pos = transform_point(pose.prev_transform, block.centre);
        block.prev_rot = to_angles(pose.prev_transform);
        block.vel = block.pos - block.prev_pos;
        block.spin = {static_cast<Angle>(block.rot.x - block.prev_rot.x), static_cast<Angle>(block.rot.y - block.prev_rot.y),
                      static_cast<Angle>(block.rot.z - block.prev_rot.z)};
        middles[i] = block.pos;
        far[i] = 0.25f * block.radius + square_root(sum_of_squares(block.pos.x, block.pos.z));
        if ((ring_group_flags(stage, i + 1) & 1) != 0 && furthest < far[i]) {
            furthest = far[i];
        }
    }
    const float spins = 6.0f * (1.0f + random_part(world));
    const float scale = 1.0f / std::max(furthest, 0.001f);
    const float turn = 2700.0f / (65536.0f * spins);
    for (int i = 0; i < count; ++i) {
        RingBlock& block = ring.blocks[static_cast<std::size_t>(i)];
        if ((ring_group_flags(stage, i + 1) & 1) == 0) {
            block.state = block_rest;
            block.timer = static_cast<std::int16_t>(1.0f + 60.0f * random_part(world));
            continue;
        }
        float t = 2700.0f * (1.0f - far[i] * scale);
        t += turn * arc_tangent(middles[i].x, middles[i].z);
        t += 30.0f * random_part(world);
        if (t < 0) {
            t = 1.0f + 60.0f * random_part(world);
        }
        block.timer = static_cast<std::int16_t>(t);
        block.wait = static_cast<std::int16_t>(90.0f + 60.0f * (1.0f - far[i] * scale));
    }
}

void start_ring(World& world, const Stage& stage, RingSetup setup) {
    FightRing& ring = world.fight.ring;
    ring.setup = setup;
    switch (setup) {
    case RingSetup::boxes:
        break;
    case RingSetup::walls:
        start_walls(world);
        break;
    case RingSetup::panels:
        start_panels(world, stage);
        break;
    case RingSetup::falling:
        start_falling(world, stage);
        break;
    }
}

// every group but the floor where it is now; the parts are put on top
static void hold_groups(World& world, const Stage& stage) {
    for (std::size_t i = 1; i < stage.groups.size() && i < world.groups.size(); ++i) {
        world.groups[i].prev_transform = world.groups[i].transform = identity();
    }
}

static void fade_to_one(float& c) {
    if (c > 1.0f) {
        c += 0.1f * (0.95f - c);
        c = std::max(c, 1.0f);
    } else if (c < 1.0f) {
        c += 0.1f * (1.05f - c);
        c = std::min(c, 1.0f);
    }
}

// a wall fell flat: three items along its top. decomp2: fight_wall_drop_items
static void drop_wall_items(World& world, const Stage& stage, int index) {
    const Mtx m = wall_mtx(index, world.fight.ring.walls[static_cast<std::size_t>(index)].dir);
    for (int i = 3; i > 0; --i) {
        const FightItemKind kind = random_fight_item(world);
        const Vec3 pos = transform_point(m, {5.0f * i - 10.0f, 5.0f * (0.5f + 0.5f * random_part(world)), 0});
        const float up = (1.0f + 0.5f * random_part(world)) / 12.0f;
        Vec3 way = with_length({-pos.x, 0, -pos.z}, (0.25f + 1.25f * random_part(world)) / 12.0f);
        if (0 > pos.y) {
            way.y = -pos.y / 30.0f;
        }
        throw_fight_item(world, stage, pos, Vec3{0, up, 0} + way, kind);
    }
}

// decomp2: fight_stage4_main
static void step_walls(World& world, const Stage& stage) {
    Fight& fight = world.fight;
    FightRing& ring = fight.ring;
    hold_groups(world, stage);
    const bool late = left_of_round(fight) < late_walls;
    if (ring.standing && fight.phase != FightPhase::sudden && fight.phase != FightPhase::results && late) {
        ring.standing = 0;
        for (RingWall& wall : ring.walls) {
            if (!wall.fallen) {
                wall.fallen = 1;
                wall.flags &= static_cast<std::uint8_t>(~2);
                wall.vel.z += -0.002f * random_part(world) - 0.002f;
            }
        }
    }
    std::uint32_t timer = world.tick;
    Vec3 limit = {0, 1, -0.3f};
    normalize(limit);
    for (int w = 0; w < ring_walls; ++w) {
        RingWall& wall = ring.walls[static_cast<std::size_t>(w)];
        const Mtx before = wall_mtx(w, wall.dir);
        timer += 20;
        for (std::uint8_t& wait : wall.hit_wait) {
            wait -= wait > 0;
        }
        wall.add.x += 0.09f * (-0.05f - wall.add.x);
        wall.add.y += 0.092f * (-0.05f - wall.add.y);
        wall.add.z += 0.1f * (-0.05f - wall.add.z);
        const bool flash = !wall.fallen && ((wall.life < 8 && (timer & 0x1F) == 0) || (wall.life < 16 && (timer & 0x3F) == 0));
        if (flash) {
            wall.mul = {1.0f, 0.8f, 0.75f};
            wall.add = wall.add + Vec3{0.2f, 0.05f, 0.05f};
        } else {
            fade_to_one(wall.mul.x);
            fade_to_one(wall.mul.y);
            fade_to_one(wall.mul.z);
        }
        if (!wall.fallen) {
            wall.vel = wall.vel + with_length({0, 1.1f - wall.dir.y, -wall.dir.z}, 0.012f);
        }
        wall.vel.y += 0.008f * -1.0f;
        wall.vel.y *= 0.9f;
        wall.vel.z *= 0.9f;
        float into = -dot_fused(wall.dir, wall.vel);
        wall.vel.y += into * wall.dir.y;
        wall.vel.z += into * wall.dir.z;
        wall.dir.y += wall.vel.y;
        wall.dir.z += wall.vel.z;
        normalize(wall.dir);
        if (dot_fused(limit, wall.dir) < 0) {
            wall.dir.y = limit.z;
            wall.dir.z = -limit.y;
            into = dot_fused(limit, wall.vel);
            if (into < 0) {
                into *= -2.0f;
                wall.vel.y += into * limit.y;
                wall.vel.z += into * limit.z;
                if ((wall.flags & 2) != 0 && wall.fallen) {
                    wall.flags &= static_cast<std::uint8_t>(~2);
                    drop_wall_items(world, stage, w);
                    add_fight_cue(world, FightCue::wall_fall, 0, transform_point(before, {0, 0, 0}), 0);
                }
                if ((wall.flags & 1) != 0) {
                    wall.flags &= static_cast<std::uint8_t>(~1);
                    add_fight_cue(world, FightCue::wall_fall, 0, transform_point(before, {0, 0, 0}), 1);
                }
            }
        }
        if (wall.dir.z > 0) {
            wall.dir.z = 0;
            normalize(wall.dir);
            if (wall.vel.z > 0) {
                wall.vel.z *= -1.0f;
            }
        }
        const Mtx now = wall_mtx(w, wall.dir);
        for (std::size_t i = 1; i < stage.groups.size() && i < world.groups.size(); ++i) {
            if (stage.groups[i].id == w + 1) {
                world.groups[i].transform = now;
                world.groups[i].prev_transform = before;
            }
        }
    }
}

// decomp2: fight_wall_hit
static void hit_walls(World& world, const Stage& stage, int type, int player, int group, float speed) {
    const int id = stage.groups[static_cast<std::size_t>(group)].id;
    for (int w = 0; w < ring_walls; ++w) {
        RingWall& wall = world.fight.ring.walls[static_cast<std::size_t>(w)];
        if (id != w + 1) {
            continue;
        }
        if (type == 1) {
            const bool again = wall.hit_wait[static_cast<std::size_t>(player)] != 0;
            wall.hit_wait[static_cast<std::size_t>(player)] = 2;
            if (again) {
                continue;
            }
        }
        speed = std::fabs(speed);
        if (!wall.fallen) {
            const int damage = speed > 0.01f ? (type == 0 ? 4 : 1) : 0;
            if (damage > 0) {
                wall.life = static_cast<std::int16_t>(wall.life - damage);
                if (wall.life < 0) {
                    wall.fallen = 1;
                    wall.life = 0;
                }
            }
            const float flash = 0.125f * damage;
            wall.add.x += 0.5f * (1.1f * flash - wall.add.x);
            wall.add.y += 0.5f * (flash - wall.add.y);
            wall.add.z += 0.5f * (flash - wall.add.z);
        }
        wall.vel.z += -0.15f * (wall.dir.y * speed);
    }
}

// decomp2: fight_panel_target
static Vec3 panel_target(const FightRing& ring, int id) {
    switch (ring.panel_mode) {
    case panels_up:
        return {0, 0, panel_up};
    case panels_turns:
        return {0, 0, (((ring.panel_steps << 6) + (id << 13)) & 0x2000) != 0 ? panel_up : panel_down};
    case panels_wave: {
        const int at = static_cast<int>(ring.panel_phase + 65536.0f * ((1.0f / 12.0f) * id));
        return {0, 0, sine(static_cast<Angle>(at)) < 0 ? panel_up : panel_down};
    }
    default:
        return {0, 0, panel_down};
    }
}

// decomp2: fight_panels_step
static void step_panel_modes(World& world) {
    Fight& fight = world.fight;
    FightRing& ring = fight.ring;
    if (ring.panel_mode == panels_wave) {
        ring.panel_phase = static_cast<std::int16_t>(ring.panel_phase + static_cast<int>(256.0f * (0.0011111111f * ring.panel_steps)) + 0x40);
    }
    ring.panel_steps += 1;
    if (fight.phase == FightPhase::sudden || fight.phase == FightPhase::sudden_countdown) {
        if (ring.panel_mode != panels_down) {
            ring.panel_mode = panels_down;
            ring.panel_steps = 0;
            ring.panel_phase = 0;
        }
        return;
    }
    const PanelStep& step = panel_steps[std::min<int>(ring.panel_step, 7)];
    if (!(step.when > left_of_round(fight))) {
        return;
    }
    PanelMode mode = step.mode;
    if (ring.panel_mode != mode) {
        if (mode == panels_items) {
            for (int i = ring_panels; i > 0; --i) {
                if (i % 3 == 0) {
                    ring.panels[static_cast<std::size_t>(ring_panels - i)].item = 1;
                }
            }
            mode = panels_up;
        } else if (mode == panels_wave) {
            ring.panel_phase = static_cast<std::int16_t>(static_cast<int>(random_part(world) * 32767.0f));
        } else {
            ring.panel_phase = 0;
        }
        ring.panel_mode = mode;
        ring.panel_steps = 0;
    }
    ring.panel_step = static_cast<std::uint8_t>(std::min(ring.panel_step + 1, 7));
}

static void drop_panel_item(World& world, const Stage& stage, RingPanel& panel) {
    if (!panel.item) {
        return;
    }
    panel.item = 0;
    const Mtx& m = world.groups[panel.group].transform;
    throw_to_middle(world, stage, {m.m[0][3], m.m[1][3], m.m[2][3]}, 1.0f / 12.0f, 1.0f / 12.0f);
}

static void arrive(float& pos, float& vel, float target, float delta) {
    if (delta * (target - pos) < 0) {
        pos = target;
        if (vel * delta > 0) {
            vel = std::fabs(vel) > 0.03f ? vel * -0.5f : 0.0f;
        }
    }
}

static float accelerate(float delta) {
    return delta < 0 ? -0.016f : delta > 0 ? 0.016f : 0.0f;
}

// decomp2: fight_panel_main
static void step_panel(World& world, const Stage& stage, RingPanel& panel) {
    FightRing& ring = world.fight.ring;
    for (std::uint8_t& wait : panel.hit_wait) {
        wait -= wait > 0;
    }
    panel.push_vel *= 0.9f;
    panel.push_vel += -0.4f * panel.push;
    panel.push += panel.push_vel;
    const Vec3 want = panel_target(ring, panel.id);
    const bool same = want.x == panel.target.x && want.y == panel.target.y && want.z == panel.target.z;
    switch (panel.state) {
    case 0:
        if (!same && want.z != panel.target.z) {
            panel.state = want.z > panel.target.z ? 1 : 3;
            ring.panel_sound = 1;
        }
        break;
    case 1:
    case 2:
        if (panel.state == 1) {
            panel.state = 2;
            panel.timer = 15;
            panel.upright = 0;
        }
        panel.timer -= 1;
        if (panel.timer > 6) {
            panel.colour.x += 0.3f * (2.0f - panel.colour.x);
            panel.colour.y += 0.3f * (1.0f - panel.colour.y);
            panel.colour.z += 0.3f * (1.0f - panel.colour.z);
        }
        if (same) {
            panel.state = 0;
        }
        if (panel.timer == 0) {
            panel.state = 0;
            panel.target = want;
            drop_panel_item(world, stage, panel);
        }
        break;
    case 3:
    case 4:
        if (panel.state == 3) {
            panel.state = 4;
            panel.timer = 15;
            panel.swings = 1;
            panel.upright = 1;
        }
        panel.colour.x += 0.3f * (2.5f - panel.colour.x);
        panel.colour.y += 0.3f * (2.4f - panel.colour.y);
        panel.colour.z += 0.3f * (1.0f - panel.colour.z);
        if (same) {
            panel.state = 0;
        }
        panel.timer -= 1;
        if (panel.timer == 0) {
            panel.state = 0;
            panel.target = want;
        }
        break;
    default:
        if (want.z == panel_down) {
            panel.state = 0;
        }
        break;
    }
    const Vec3 target = panel.target;
    panel.vel.x *= 0.95f;
    panel.vel.y *= 0.98f;
    panel.vel.z *= 0.95f;
    const Vec3 delta = target - panel.pos;
    panel.vel = panel.vel + Vec3{accelerate(delta.x), accelerate(delta.y), accelerate(delta.z)};
    panel.pos = panel.pos + panel.vel;
    arrive(panel.pos.x, panel.vel.x, target.x, delta.x);
    arrive(panel.pos.y, panel.vel.y, target.y, delta.y);
    arrive(panel.pos.z, panel.vel.z, target.z, delta.z);
    if (panel.swings) {
        panel.swing_vel += -64.0f * sine(static_cast<int>(panel.swing));
        panel.swing_vel *= 0.96f;
        panel.swing += panel.swing_vel;
        if (panel.swing > 0) {
            panel.swing = 0;
            if (panel.swing_vel > 0) {
                panel.swing_vel *= -(0.5f + 0.2f * random_part(world));
            }
        }
    }
    if (panel.upright) {
        panel.tilt_vel += -64.0f * sine(static_cast<int>(panel.tilt));
        panel.tilt_vel *= 0.96f;
        panel.tilt += panel.tilt_vel;
        if (panel.tilt > 0) {
            panel.tilt = 0;
            if (panel.tilt_vel > 0) {
                panel.tilt_vel *= -(0.3f + 0.2f * random_part(world));
            }
        }
    } else {
        panel.tilt_vel += -64.0f;
        panel.tilt_vel *= 0.96f;
        panel.tilt += panel.tilt_vel;
        if (panel.tilt < -9216.0f) {
            panel.tilt = -9216.0f;
            if (panel.tilt_vel < 0) {
                panel.tilt_vel *= -(0.3f + 0.2f * random_part(world));
            }
        }
    }
    for (float* c : {&panel.colour.x, &panel.colour.y, &panel.colour.z}) {
        if (*c > 0) {
            *c += 0.1f * (-0.01f - *c);
            *c = std::max(*c, 0.0f);
        }
    }
}

// decomp2: fight_stage5_main
static void step_panels(World& world, const Stage& stage) {
    FightRing& ring = world.fight.ring;
    std::array<Mtx, ring_panels> before;
    for (int p = 0; p < ring_panels; ++p) {
        before[static_cast<std::size_t>(p)] = world.groups[ring.panels[static_cast<std::size_t>(p)].group].transform;
    }
    hold_groups(world, stage);
    step_panel_modes(world);
    for (int p = 0; p < ring_panels; ++p) {
        RingPanel& panel = ring.panels[static_cast<std::size_t>(p)];
        if (panel.group == 0) {
            continue;
        }
        step_panel(world, stage, panel);
        Mtx m = panel_base(panel.group);
        translate(m, {panel.pos.x, panel.pos.y, panel.pos.z + panel.push});
        rotate_x(m, static_cast<int>(panel.swing));
        translate(m, {0, 0, -panel.pos.z});
        rotate_x(m, static_cast<int>(panel.tilt));
        translate(m, {0, 0, panel.pos.z});
        world.groups[panel.group].transform = m;
        world.groups[panel.group].prev_transform = before[static_cast<std::size_t>(p)];
    }
    if (ring.panel_sound && world.fight.steps > 30) {
        add_fight_cue(world, FightCue::panels, 0, {});
    }
    ring.panel_sound = 0;
}

// decomp2: fight_panel_hit
static void hit_panels(World& world, const Stage& stage, int type, int player, int group, float speed, Vec3 normal) {
    for (RingPanel& panel : world.fight.ring.panels) {
        if (panel.group == 0 || group != panel.group) {
            continue;
        }
        if (type == 1) {
            const bool again = panel.hit_wait[static_cast<std::size_t>(player)] != 0;
            panel.hit_wait[static_cast<std::size_t>(player)] = 2;
            if (again) {
                continue;
            }
        }
        speed = std::fabs(speed);
        if (type == 1) {
            speed *= 0.1f;
        }
        speed = std::min(speed, 0.5f);
        const float push = speed * (1.0f - panel.pos.z / 3.2f);
        if (push > 0) {
            const Vec3 v = with_length(inverse_vector(panel_base(panel.group), normal), push);
            panel.push_vel -= v.y;
        }
        if (speed > 0.4f && panel.pos.z < 0.2f) {
            // knocked off: it comes back up from below
            panel.pos.z = panel.target.z = panel_down;
            panel.vel = {};
            panel.swings = 0;
            panel.swing = -28672.0f;
            panel.swing_vel = 0;
            panel.upright = 1;
            panel.tilt = panel.tilt_vel = 0;
            panel.push = panel.push_vel = 0;
            panel.state = 5;
            drop_panel_item(world, stage, panel);
        }
    }
}

static void damp(Angle& spin, float by) {
    if (spin != 0) {
        spin = static_cast<Angle>(by * spin);
    }
}

static void damp_block(RingBlock& block, float move, float turn) {
    block.vel = block.vel * move;
    damp(block.spin.x, turn);
    damp(block.spin.y, turn);
    damp(block.spin.z, turn);
}

static void kick_spin(World& world, RingBlock& block, float most) {
    block.spin.x = static_cast<Angle>(block.spin.x + static_cast<Angle>(most * (random_part(world) - 0.5f)));
    block.spin.y = static_cast<Angle>(block.spin.y + static_cast<Angle>(most * (random_part(world) - 0.5f)));
    block.spin.z = static_cast<Angle>(block.spin.z + static_cast<Angle>(most * (random_part(world) - 0.5f)));
}

static Mtx block_mtx(const RingBlock& block, Vec3 pos, Angles rot) {
    Mtx m = translation(pos);
    rotate_y(m, rot.y);
    rotate_x(m, rot.x);
    rotate_z(m, rot.z);
    translate(m, -block.centre);
    return m;
}

// decomp2: fight_stage6_main
static void step_falling(World& world, const Stage& stage) {
    FightRing& ring = world.fight.ring;
    const bool let_go = world.fight.phase != FightPhase::sudden_countdown;
    const int count = std::min(static_cast<int>(stage.groups.size()) - 1, ring_blocks);
    for (int i = 0; i < count; ++i) {
        RingBlock& block = ring.blocks[static_cast<std::size_t>(i)];
        switch (block.state) {
        case block_start:
            damp_block(block, 0.8f, 0.8f);
            block.wait -= 1;
            if (block.wait < 0 || let_go) {
                block.state = block_rest;
                block.vel = block.vel + Vec3{block.pos.x * 0.01f, -(0.02f * random_part(world)), block.pos.z * 0.01f};
            }
            break;
        case block_rest:
            damp_block(block, 0.8f, 0.8f);
            block.timer -= 1;
            if (block.timer < 0) {
                block.state = block_loose;
                block.timer = static_cast<std::int16_t>(60.0f * (0.25f + 0.25f * random_part(world)));
                const float by = 1.0f / block.radius;
                const Vec3 out = with_length({block.pos.x, 0, block.pos.z}, by * (0.03f * random_part(world)));
                block.vel = block.vel + Vec3{out.x, -0.1f * (by * random_part(world)), out.z};
                kick_spin(world, block, 1024.0f / block.radius);
                damp_block(block, 0.8f, 0.82f);
                block.timer -= 1;
            }
            break;
        case block_loose:
            damp_block(block, 0.8f, 0.82f);
            block.timer -= 1;
            if (block.timer < 0) {
                block.state = block_fall;
                const float t = 0.3f * random_part(world) / (10.0f * block.radius);
                block.vel.x += block.pos.x * t;
                block.vel.z += block.pos.z * t;
                kick_spin(world, block, 1280.0f / block.radius);
                block.vel.y += -0.016f;
                damp_block(block, 0.98f, 0.99f);
            }
            break;
        default:
            block.vel.y += -0.016f;
            damp_block(block, 0.98f, 0.99f);
            break;
        }
        block.prev_pos = block.pos;
        block.pos = block.pos + block.vel;
        block.prev_rot = block.rot;
        block.rot = {static_cast<Angle>(block.rot.x + block.spin.x), static_cast<Angle>(block.rot.y + block.spin.y),
                     static_cast<Angle>(block.rot.z + block.spin.z)};
        GroupPose& pose = world.groups[static_cast<std::size_t>(i + 1)];
        pose.transform = block_mtx(block, block.pos, block.rot);
        pose.prev_transform = block_mtx(block, block.prev_pos, block.prev_rot);
    }
}

// after the stage's own motion. decomp2: fight_stage_callback
void step_ring(World& world, const Stage& stage) {
    switch (world.fight.ring.setup) {
    case RingSetup::boxes:
        break;
    case RingSetup::walls:
        step_walls(world, stage);
        break;
    case RingSetup::panels:
        step_panels(world, stage);
        break;
    case RingSetup::falling:
        step_falling(world, stage);
        break;
    }
}

// decomp2: fight_stage_hit
void hit_ring(World& world, const Stage& stage, int type, int player, int group, float speed, Vec3 normal) {
    if (group <= 0 || group >= static_cast<int>(stage.groups.size()) || player < 0 || player >= max_players) {
        return;
    }
    switch (world.fight.ring.setup) {
    case RingSetup::walls:
        hit_walls(world, stage, type, player, group, speed);
        break;
    case RingSetup::panels:
        hit_panels(world, stage, type, player, group, speed, normal);
        break;
    case RingSetup::boxes:
    case RingSetup::falling:
        break;
    }
}
