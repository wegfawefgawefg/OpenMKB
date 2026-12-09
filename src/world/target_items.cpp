// Monkey Target's bananas, bombs and spikes. decomp: item_pilot.c, mini_pilot.c
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/step.hpp"

#include <algorithm>

using enum TargetItemKind;

struct ItemSpot {
    Vec3 pos;
    TargetItemKind kind;
};

// the same every round
static constexpr ItemSpot ramp_bananas[] = {
    {{5.8f, 54, 286}, banana}, {{-5.8f, 54, 286}, banana}, {{0, 46.9f, 286}, bunch},
    {{0, 50, 70}, bunch},      {{0, 70, 145}, bunch},      {{0, 80, 200}, bunch},
    {{-15, 62.2f, 304.9f}, bunch}, {{15, 62.2f, 304.9f}, bunch},
};

static constexpr Vec3 stage_bunches[target_stages][10] = {
    {{0, 50, -330}, {0, 37, -385}, {0, 43, -505}, {0, 35, -596}, {-78, 30, -293},
     {78, 30, -293}, {-80, 30, -575}, {80, 30, -575}, {-26, 18, -625}, {26, 18, -625}},
    {{-100, 60, 75}, {100, 60, 75}, {-172, 60, -65}, {172, 60, -65}, {-234, 35, -489},
     {234, 35, -489}, {-150, 30, -544}, {150, 30, -544}},
    {{-185, 58, 46}, {185, 58, 46}, {-338, 55, -135}, {338, 55, -135}, {-356, 40, -395},
     {356, 40, -395}, {-271, 50, -450}, {271, 50, -450}, {-181.5f, 47, -506},
     {181.5f, 47, -506}},
};
static constexpr int stage_bunch_counts[target_stages] = {10, 8, 10};

// where spikes hang
struct Cluster {
    Vec3 pos;
    float size;
    int count;
};
static constexpr Cluster clusters[target_stages][3] = {
    {{{0, 10, -200}, 200, 25}, {{0, 10, -450}, 150, 20}, {{0, 10, -650}, 130, 14}},
    {{{-350, 15, -400}, 200, 25}, {{0, 10, -400}, 200, 27}, {{350, 15, -398}, 200, 25}},
    {{{-480, 10, -315}, 150, 23}, {{480, 10, -315}, 150, 23}, {{0, 10, -600}, 150, 15}},
};

// over the targets, where bananas and bombs drop
struct Area {
    Vec3 pos;
    float size_x, size_z;
};
static constexpr Area areas[target_stages][3] = {
    {{{0, 10, -200}, 80, 80}, {{0, 10, -450}, 30, 30}, {{0, 10, -650}, 24, 35}},
    {{{-350, 22, -400}, 49, 49}, {{0, 10, -400}, 60, 60}, {{350, 21, -398}, 60, 60}},
    {{{-480, 10, -315}, 40, 40}, {{480, 10, -315}, 40, 40}, {{0, 10, -600}, 10, 10}},
};
static constexpr int area_picks[target_stages][16] = {
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2},
    {0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2},
    {0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 2, 2},
};
static constexpr int target_bananas[target_stages] = {30, 30, 23};

// game 2's, the same every round. decomp2: pilot2RampItems, pilot2StageItems0..2
static constexpr ItemSpot ramp_items2[] = {
    {{5.8f, 54, 286}, banana}, {{-5.8f, 54, 286}, banana}, {{0, 80, 200}, bunch}, {{0, 75, 160}, bunch},
    {{0, 65, 120}, bunch}, {{0, 107.5937f, 29.18009f}, bunch}, {{0, 108.6562f, 7.100487f}, bunch},
    {{0, 109.7512f, -18.13877f}, bunch}, {{0, 110.5605f, -43.3886f}, bunch},
    {{0, 110.855f, -68.64919f}, bunch}, {{0, 110.4852f, -93.9087f}, bunch},
    {{0, 109.5073f, -119.1522f}, bunch}, {{0, 108.0495f, -144.3727f}, bunch},
    {{0, 106.001f, -169.5515f}, bunch}, {{0, 103.2142f, -194.6595f}, bunch},
    {{0, 99.81624f, -219.6925f}, bunch}, {{0, 95.9297f, -244.6545f}, bunch},
    {{0, 91.6085f, -269.5447f}, bunch}, {{0, 86.5f, -296.509f}, score},
    {{0, 68.31971f, 32.5537f}, bunch}, {{0.541798f, 72.84176f, 11.60208f}, bunch},
    {{0.256536f, 76.28011f, -9.527932f}, bunch}, {{0, 77.48203f, -30.84716f}, score},
    {{-8.301256f, 77.48203f, -30.84716f}, bunch}, {{-11.75644f, 75.5571f, -52.04737f}, bunch},
    {{-15.53655f, 71.1351f, -72.82547f}, bunch}, {{-19.55349f, 65.26956f, -93.20366f}, bunch},
    {{-23.7488f, 58.79947f, -113.3638f}, bunch}, {{-27.8609f, 52.30811f, -133.5343f}, bunch},
    {{-31.49347f, 46.21225f, -153.9177f}, bunch}, {{-34.31579f, 40.8601f, -174.6334f}, bunch},
    {{-36.11445f, 36.45842f, -195.6841f}, bunch}, {{-36.87588f, 32.87568f, -216.9527f}, bunch},
    {{-36.55728f, 29.96179f, -238.3344f}, bunch}, {{-35.00808f, 27.62819f, -259.7328f}, bunch},
    {{-32.06483f, 25.83089f, -281.0363f}, bunch}, {{-28.07143f, 24.5362f, -302.2074f}, bunch},
    {{-23.70468f, 23.68552f, -323.3287f}, bunch}, {{8.301256f, 77.48203f, -30.84716f}, bunch},
    {{11.75644f, 75.5571f, -52.04737f}, bunch}, {{15.53655f, 71.1351f, -72.82547f}, bunch},
    {{19.55349f, 65.26956f, -93.20366f}, bunch}, {{23.7488f, 58.79947f, -113.3638f}, bunch},
    {{27.8609f, 52.30811f, -133.5343f}, bunch}, {{31.49347f, 46.21225f, -153.9177f}, bunch},
    {{34.31579f, 40.8601f, -174.6334f}, bunch}, {{36.11445f, 36.45842f, -195.6841f}, bunch},
    {{36.87588f, 32.87568f, -216.9527f}, bunch}, {{36.55728f, 29.96179f, -238.3344f}, bunch},
    {{35.00808f, 27.62819f, -259.7328f}, bunch}, {{32.06483f, 25.83089f, -281.0363f}, bunch},
    {{28.07143f, 24.5362f, -302.2074f}, bunch}, {{23.70468f, 23.68552f, -323.3287f}, bunch},
};
static constexpr ItemSpot stage_items2_0[] = {
    {{30, 30, -450}, score}, {{-30, 30, -450}, score}, {{0, 40, -400}, grip}, {{0, 60, -500}, score},
    {{0, 80, -500}, stop}, {{0, 30, -1000}, score}, {{0, 59.17567f, -672.3141f}, bunch},
    {{0, 60.47882f, -704.647f}, bunch}, {{0, 60.46866f, -737.0015f}, bunch},
    {{0, 57.72766f, -769.2299f}, bunch}, {{0, 52.04792f, -801.08f}, bunch},
    {{0, 44.830353f, -832.62354f}, bunch}, {{0, 32.6235f, -1192.582f}, bunch},
    {{0, 31.87532f, -1228.679f}, bunch}, {{0, 30.62992f, -1264.762f}, bunch},
    {{0, 28.44606f, -1300.8f}, bunch}, {{-30, 60, -1400}, stop}, {{30, 60, -1400}, stop},
};
static constexpr ItemSpot stage_items2_1[] = {
    {{70, 30, -460}, score}, {{60, 30, -470}, score}, {{-70, 30, -460}, score},
    {{-60, 30, -470}, score}, {{0, 60, -370}, grip}, {{0, 90, -370}, stop},
};
static constexpr ItemSpot stage_items2_2[] = {
    {{30, 30, -470}, score}, {{-30, 30, -470}, score}, {{30, 30, -530}, score},
    {{-30, 30, -530}, score}, {{0, 40, -400}, grip}, {{0, 20, -500}, score},
    {{0, 35, -500}, score}, {{0, 50, -500}, score}, {{0, 70, -500}, stop},
};
static constexpr int target_bombs[target_stages] = {90, 90, 60};

// decomp2: pilot2ItemInfo
static float item_radius(Game game, TargetItemKind kind) {
    switch (kind) {
    case banana:
    case falling_banana:
        return game == Game::two ? 1.0f : 0.5f;
    case bunch:
        return game == Game::two ? 3.0f : 0.75f;
    case score:
    case grip:
    case stop:
        return 3;
    case bomb:
        return 1;
    case spike:
        return 5;
    }
    return 0;
}

// the C library's rand() of old
float random_part(World& world) {
    world.random.state = world.random.state * 1103515245 + 12345;
    return static_cast<float>(world.random.state >> 16 & 0x7FFF) / 32767.0f;
}

static void add_item(World& world, Vec3 pos, TargetItemKind kind, int group) {
    Target& target = world.target;
    if (target.item_count >= max_target_items) {
        return;
    }
    TargetItem& item = target.items[target.item_count++];
    item = {};
    item.pos = pos;
    item.kind = kind;
    item.group = static_cast<std::uint8_t>(group);
    item.there = 1;
}

// the part of a moving target under a place. decomp: pilot_area_anim_group
static int area_group(int stage, int area, Vec3 off) {
    const auto sixth = [](float y, float x, int part) {
        return static_cast<std::uint16_t>(arc_tangent(y, x)) / part;
    };
    if (stage == 0 && area == 1) {
        const float away = square_root(sum_of_squares(off.x, off.z));
        return away < 6.0117 ? 4 : away < 15.0046 ? 3 : 2;
    }
    if (stage == 2 && area == 0) {
        static constexpr int groups[] = {16, 15, 17};
        return groups[std::min(sixth(-off.x, -off.z, 0x5555), 2)];
    }
    if (stage == 2 && area == 1) {
        static constexpr int groups[] = {13, 9, 14, 10, 11, 12};
        return groups[std::min(sixth(-off.x, -off.z, 0x2AAA), 5)];
    }
    if (stage == 2 && area == 2) {
        static constexpr int groups[] = {6, 2, 7, 3, 4, 5};
        return groups[std::min(sixth(-off.z, off.x, 0x2AAA), 5)];
    }
    return 0;
}

static void scatter(World& world, TargetItemKind kind, int count) {
    const int stage = world.target.stage;
    for (int i = 0; i < count; ++i) {
        const int pick = area_picks[stage][to_int(random_part(world) * 32767.0) & 15];
        const Area& area = areas[stage][pick];
        Vec3 off = {};
        off.x = static_cast<float>(area.size_x * random_part(world) - 0.5 * area.size_x);
        off.z = static_cast<float>(area.size_z * random_part(world) - 0.5 * area.size_z);
        add_item(world, area.pos + off, kind, area_group(stage, pick, off));
    }
}

// decomp2: pilot2_turn_start
static void place_items2(World& world) {
    for (const ItemSpot& spot : ramp_items2) {
        add_item(world, spot.pos, spot.kind, 0);
    }
    const auto place = [&](const auto& spots) {
        for (const ItemSpot& spot : spots) {
            add_item(world, spot.pos, spot.kind, 0);
        }
    };
    switch (world.target.stage) {
    case 0:
        place(stage_items2_0);
        break;
    case 1:
        place(stage_items2_1);
        break;
    default:
        place(stage_items2_2);
        break;
    }
}

// decomp: pilot_place_bananas
void place_bananas(World& world, const Stage&) {
    world.target.item_count = 0;
    if (world.target.game == Game::two) {
        place_items2(world);
        return;
    }
    const int stage = world.target.stage;
    for (const ItemSpot& spot : ramp_bananas) {
        add_item(world, spot.pos, spot.kind, 0);
    }
    for (int i = 0; i < stage_bunch_counts[stage]; ++i) {
        add_item(world, stage_bunches[stage][i], bunch, 0);
    }
    scatter(world, falling_banana, target_bananas[stage]);
}

// decomp: pilot_apply_prize
void place_prize(World& world) {
    const int stage = world.target.stage;
    switch (world.target.prize) {
    case TargetPrize::nothing:
    case TargetPrize::guide:
        break;
    case TargetPrize::spikes:
        for (const Cluster& cluster : clusters[stage]) {
            for (int i = 0; i < cluster.count; ++i) {
                Vec3 pos = cluster.pos;
                pos.x += cluster.size * (random_part(world) - 0.5f);
                pos.y += 4.0f + 40.0f * random_part(world);
                pos.z += cluster.size * (random_part(world) - 0.5f);
                add_item(world, pos, spike, 0);
            }
        }
        break;
    case TargetPrize::bombs:
        scatter(world, bomb, target_bombs[stage]);
        break;
    }
}

// falls until it lies on the target
static void drop_item(const World& world, const Stage& stage, TargetItem& item) {
    if (item.settled) {
        return;
    }
    item.vel.y = static_cast<float>(item.vel.y - 0.008);
    item.pos = item.pos + item.vel;
    const Mtx& group = world.groups[item.group].transform;
    const FloorHit floor = find_floor(world, stage, transform_point(group, item.pos));
    const float radius = item_radius(world.target.game, item.kind);
    if (floor.hit) {
        const float y = inverse_point(group, floor.pos).y;
        if (item.pos.y - y < radius) {
            item.pos.y = y + radius;
            item.settled = item.vel.y > -0.04f;
            item.vel.y = static_cast<float>(item.vel.y * -0.4);
        }
    } else if (item.pos.y < -1) {
        item.there = 0;
    }
}

// makes for where a ball coming at it will be
static void hunt(const World& world, TargetItem& item) {
    for (int i = 0; i < max_players; ++i) {
        const Ball& ball = world.balls[i];
        if (!world.target.fliers[i].in) {
            continue;
        }
        Vec3 way = ball.pos - item.pos;
        if (!(length(way) < 60) || !(dot_fused(ball.vel, way) < 0)) {
            continue;
        }
        way = way + ball.vel * 60;
        normalize(way);
        way = way * 0.005f;
        if (item.pos.y < 30 && item.vel.y < 0) {
            way.y = 0;
            item.vel.y = static_cast<float>(item.vel.y * 0.9);
        }
        item.vel = item.vel + way;
        if (length(item.vel) > 0.064814814814814811) {
            normalize(item.vel);
            item.vel = item.vel * 0.064814814814814811f;
        }
        item.pos = item.pos + item.vel;
        return;
    }
    item.vel = item.vel * 0.9f;
    item.pos = item.pos + item.vel;
}

// game 2's bunch makes for every ball coming at it. decomp2: item_pilot_tick
static void draw_near(const World& world, TargetItem& item) {
    int coming = 0;
    for (int i = 0; i < max_players; ++i) {
        const Ball& ball = world.balls[i];
        if (!world.target.fliers[i].in) {
            continue;
        }
        Vec3 way = ball.pos - item.pos;
        if (!(length(way) < 30) || !(dot_fused(ball.vel, way) < 0)) {
            continue;
        }
        coming += 1;
        way = way + ball.vel * 60;
        normalize(way);
        way = way * 0.02f;
        if (item.pos.y < 30 && item.vel.y < 0) {
            way.y = 0;
            item.vel.y = static_cast<float>(item.vel.y * 0.9);
        }
        item.vel = item.vel + way;
    }
    if (coming == 0) {
        item.vel = item.vel * 0.9f;
    }
    if (length(item.vel) > 0.046296295f) {
        normalize(item.vel);
        item.vel = item.vel * 0.046296295f;
    }
    item.pos = item.pos + item.vel;
}

// decomp: item_pilot_collect
static void take_item(World& world, TargetItem& item, int player) {
    Flier& flier = world.target.fliers[player];
    Ball& ball = world.balls[player];
    item.there = 0;
    switch (item.kind) {
    case banana:
    case falling_banana:
    case bunch:
        if (world.target.game == Game::two) {
            flier.uncounted += item.kind == bunch ? 10 : 1; // decomp2: pilot2ItemInfo's bananas
        } else {
            flier.uncounted += item.kind == bunch ? 20 : 10;
        }
        if (world.target.powers_on) {
            const int next = static_cast<int>(flier.held) + 1;
            flier.held = next < static_cast<int>(TargetPower::count) ? static_cast<TargetPower>(next)
                                                                     : TargetPower::no_wind;
        }
        add_target_cue(world, item.kind == bunch ? TargetCue::bunch : TargetCue::banana, player);
        break;
    case bomb:
        flier.hit = 1;
        flier.bombed = 1;
        ball.vel.y = static_cast<float>(ball.vel.y + 0.92592592592592582);
        flier.tumble = 0.6f;
        if (flier.state == FlierState::fly) {
            flier.state = FlierState::crash;
            flier.state_steps = 0;
            flier.spread = std::min(flier.spread, 16.0f);
        }
        add_target_cue(world, TargetCue::bomb, player);
        break;
    case spike:
        flier.hit = 1;
        ball.vel.y = static_cast<float>(ball.vel.y + 0.1388888888888889);
        ball.vel.x = static_cast<float>(ball.vel.x + random_part(world) * 0.64814814814814814);
        ball.vel.z = static_cast<float>(ball.vel.z + random_part(world) * 0.64814814814814814);
        flier.tumble = 0.6f;
        if (flier.state == FlierState::fly) {
            flier.spread = 1;
        }
        add_target_cue(world, TargetCue::spike, player);
        break;
    case score: // decomp2: item_pilot_coli
        flier.score_items = static_cast<std::uint8_t>(std::min(flier.score_items + 1, 4));
        flier.uncounted += 10;
        add_target_cue(world, TargetCue::course_item, player);
        break;
    case grip:
        if (flier.power != TargetPower::stop) {
            flier.power = TargetPower::grip;
        }
        flier.uncounted += 10;
        add_target_cue(world, TargetCue::course_item, player);
        break;
    case stop:
        flier.power = TargetPower::stop;
        flier.uncounted += 10;
        add_target_cue(world, TargetCue::course_item, player);
        break;
    }
}

void step_target_items(World& world, const Stage& stage) {
    Target& target = world.target;
    for (int i = 0; i < target.item_count; ++i) {
        TargetItem& item = target.items[i];
        if (!item.there) {
            continue;
        }
        if (item.kind == falling_banana || item.kind == bomb) {
            drop_item(world, stage, item);
        } else if (item.kind == spike) {
            hunt(world, item);
        } else if (item.kind == bunch && target.game == Game::two) {
            draw_near(world, item);
        }
        const Vec3 pos = transform_point(world.groups[item.group].transform, item.pos);
        for (int player = 0; player < max_players; ++player) {
            const Flier& flier = target.fliers[player];
            const Ball& ball = world.balls[player];
            const bool lies = !flier.flies && flier.state >= FlierState::landed;
            if (item.there && flier.in && !flier.sunk && !lies &&
                moving_spheres_touch(ball.prev_pos, ball.pos, pos, pos, ball_radius,
                                     item_radius(target.game, item.kind))) {
                take_item(world, item, player);
            }
        }
    }
}
