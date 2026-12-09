// The core breaking apart: after 108 steps three glowing shards orbit the core's middle, splitting in
// two every few steps and leaving sparks; 7 steps later its 26 pieces fly out from the middle, the
// far ones later. decomp2: scnplay_fx.c COREBREAK (fn_1_1518A4 ..)
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/cutscene.hpp"
#include "view/draw.hpp"

#include <cmath>
#include <cstdint>
#include <string>

// decomp2: softFxNames
enum : int {
    fx_core_break = 33,
};

// efcmdl.gma's: the glow, the shard
static constexpr int glow_model = 5;
static constexpr int shard_model = 6;

static constexpr int piece_count = 26, spark_count = 512, shard_count = 64;
static constexpr float core_middle = 101.5f, shard_reach = 4.5f;

static int to_short(int angle) {
    return static_cast<std::int16_t>(angle);
}

static int to_angle(float angle) {
    return to_short(static_cast<int>(angle));
}

// decomp2: mathutil_vec_to_euler_xy: the turns y then x that take (0, 0, -1) to `dir`
static void euler_xy(Vec3 dir, int& rot_x, int& rot_y) {
    rot_y = to_short(arc_tangent(-dir.x, -dir.z));
    rot_x = to_short(arc_tangent(dir.y, square_root(dir.x * dir.x + dir.z * dir.z)));
}

// where a shard's angles put it, and its way out from the middle
static Mtx shard_turn(Vec3 turn) {
    Mtx m = translation({0, core_middle, 0});
    rotate_y(m, to_angle(turn.y));
    rotate_x(m, to_angle(turn.x));
    return m;
}

// decomp2: fn_1_1528BC: into the ring, newest first, put where its angles say
static void add_shard(CoreBreak& core, const CoreShard& from) {
    CoreShard& shard = core.shards[static_cast<std::size_t>(core.next_shard)];
    core.next_shard -= 1;
    if (core.next_shard < 0) {
        core.next_shard += shard_count;
    }
    shard = from;
    shard.active = true;
    shard.pos = transform_point(shard_turn(shard.turn), {0, -shard_reach, 0});
    shard.last_pos = shard.pos;
}

// decomp2: fn_1_152B8C
static void add_spark(CoreBreak& core, const CoreSpark& from) {
    core.sparks[static_cast<std::size_t>(core.next_spark)] = from;
    core.next_spark -= 1;
    if (core.next_spark < 0) {
        core.next_spark += spark_count;
    }
}

// decomp2: fn_1_151918, fn_1_151BFC: the stage's CORE_BROKEN_A to _Z, each going out from the middle
static void start_core(Cutscene& cutscene, CutsceneFx& fx) {
    CoreBreak& core = fx.core;
    core = {};
    core.sparks.resize(spark_count);
    core.shards.resize(shard_count);
    for (int i = 0; i < piece_count; ++i) {
        CorePiece& piece = core.pieces.emplace_back();
        piece.model = find_scene_model(cutscene, "CORE_BROKEN_" + std::string(1, static_cast<char>('A' + i)));
        if (piece.model.id >= 0) {
            piece.pos = piece.model.centre;
        }
        piece.dir = piece.pos - Vec3{0, core_middle, 0};
        const float size = length(piece.dir);
        piece.dir = size > 0 ? piece.dir * (1 / size) : piece.dir;
        piece.last_pos = piece.pos;
    }
}

// decomp2: fn_1_151CC4: once let go, each waits by how far it is from the core's axis, then flies
static void step_pieces(Cutscene& cutscene, CoreBreak& core) {
    for (CorePiece& piece : core.pieces) {
        piece.last_pos = piece.pos;
        std::copy(piece.rot, piece.rot + 3, piece.last_rot);
        if (!piece.active) {
            continue;
        }
        switch (piece.state) {
        case 0:
            piece.vel.y += -0.004f;
            break;
        case 1:
            piece.state = 2;
            piece.timer = to_short(static_cast<int>(30.0f * square_root(piece.pos.x * piece.pos.x + piece.pos.z * piece.pos.z)));
            [[fallthrough]];
        case 2:
            piece.timer = to_short(piece.timer - 1);
            if (piece.timer < 0) {
                const float f = 0.05f * cutscene_random_part(cutscene);
                piece.vel = piece.vel + piece.dir * f;
                piece.spin.x += 2048.0f * (cutscene_random_part(cutscene) - 0.5f);
                piece.spin.y += 2048.0f * (cutscene_random_part(cutscene) - 0.5f);
                piece.spin.z += 2048.0f * (cutscene_random_part(cutscene) - 0.5f);
                piece.state = 0;
            }
            break;
        default:
            break;
        }
        piece.vel = piece.vel * 0.98f;
        piece.pos = piece.pos + piece.vel;
        piece.spin = piece.spin * 0.98f;
        piece.rot[0] = to_short(piece.rot[0] + to_short(static_cast<int>(piece.spin.x)));
        piece.rot[1] = to_short(piece.rot[1] + to_short(static_cast<int>(piece.spin.y)));
        piece.rot[2] = to_short(piece.rot[2] + to_short(static_cast<int>(piece.spin.z)));
    }
}

// decomp2: fn_1_1520C8: each shard turns round the middle, jittering; splits when its timer runs out
// (the halves smaller, turning the other ways); two sparks a size moved, spread back along its path
static void step_shards(Cutscene& cutscene, CoreBreak& core) {
    for (std::size_t i = 0; i < core.shards.size(); ++i) {
        CoreShard& shard = core.shards[i];
        shard.last_pos = shard.pos;
        if (!shard.active) {
            continue;
        }
        const Vec3 last_turn = shard.turn;
        shard.turn.x += shard.turn_speed.x;
        shard.turn.y += shard.turn_speed.y;
        const float jitter = 0.25f * shard.size;
        shard.jitter.x = jitter * (cutscene_random_part(cutscene) - 0.5f);
        shard.jitter.y = jitter * (cutscene_random_part(cutscene) - 0.5f);
        shard.jitter.z = jitter * (cutscene_random_part(cutscene) - 0.5f);
        const Mtx turned = shard_turn(shard.turn);
        const Vec3 was = shard.pos;
        shard.pos = transform_point(turned, {0, -shard_reach, 0});
        euler_xy(transform_vector(turned, {0, -1, 0}), shard.rot_x, shard.rot_y);

        shard.timer -= 1;
        if (shard.timer < 0) {
            shard.size *= 0.9f;
            CoreShard half = shard;
            shard.timer = static_cast<int>(60.0f * (0.125f + 0.125f * cutscene_random_part(cutscene)));
            half.timer = static_cast<int>(60.0f * (0.125f + 0.125f * cutscene_random_part(cutscene)));
            const float x = std::fabs(shard.turn_speed.y), y = 1.25f * shard.turn_speed.x;
            shard.turn_speed.x = x;
            shard.turn_speed.y = y;
            half.turn_speed.x = x;
            half.turn_speed.y = -y;
            add_shard(core, half);
        }

        float n = shard.owed + 2.0f * length(shard.pos - was) / shard.size;
        if (n > 1.0f) {
            const float total = n;
            while (n > 1.0f) {
                const float t = n / total, u = 1 - t;
                CoreSpark spark;
                spark.life = static_cast<int>(60.0f * (0.2f + 0.05f * cutscene_random_part(cutscene)));
                Mtx m = identity();
                rotate_y(m, to_angle(shard.turn.y * t + last_turn.y * u));
                rotate_x(m, to_angle(shard.turn.x * t + last_turn.x * u));
                const Vec3 way = transform_vector(m, {0, -1, 0});
                spark.pos = Vec3{0, core_middle, 0} + way * shard_reach;
                euler_xy(way, spark.rot_x, spark.rot_y);
                spark.rot_x = to_short(spark.rot_x + 0x8000);
                spark.alpha = 1;
                spark.last_alpha = 1;
                spark.size = shard.size * (0.5f + cutscene_random_part(cutscene));
                add_spark(core, spark);
                n -= 1.0f;
            }
        }
        shard.owed = n;
    }
}

// decomp2: fn_1_152988: in over the first steps, out over the last 8
static void step_sparks(CoreBreak& core) {
    for (CoreSpark& spark : core.sparks) {
        spark.last_alpha = spark.alpha;
        if (spark.life == 0) {
            continue;
        }
        if (static_cast<float>(spark.life) < 7.5f) {
            spark.alpha *= 1.0f - 1.0f / static_cast<float>(spark.life + 1);
        } else {
            spark.alpha += 0.2f * (1 - spark.alpha);
        }
        spark.life -= 1;
    }
}

// decomp2: fn_1_1519E8
static void step_core(Cutscene& cutscene, CutsceneFx& fx) {
    CoreBreak& core = fx.core;
    switch (core.state) {
    case 0:
        core.state = 1;
        core.timer = 108;
        [[fallthrough]];
    case 1:
        core.timer -= 1;
        if (core.timer < 0) {
            core.state = 2;
        }
        break;
    case 2: {
        // three shards a third of a turn apart
        core.state = 3;
        core.timer = 7;
        CoreShard shard;
        shard.size = 0.2f;
        shard.timer = 12;
        shard.turn_speed = {273.06668f, 0.26666668f, 0};
        const float base = 65536.0f * cutscene_random_part(cutscene);
        for (int i = 3; i > 0; --i) {
            shard.turn.y = base + 21845.334f * static_cast<float>(i);
            add_shard(core, shard);
        }
        [[fallthrough]];
    }
    case 3:
        core.timer -= 1;
        if (core.timer < 0) {
            core.state = 4;
        }
        break;
    case 4:
        core.state = 5;
        for (CorePiece& piece : core.pieces) { // decomp2: fn_1_152094
            piece.active = true;
            piece.state = 1;
        }
        break;
    default:
        break;
    }
    step_pieces(cutscene, core);
    step_shards(cutscene, core);
    step_sparks(core);
    fx.frames += 1;
}

bool start_cutscene_core(Cutscene& cutscene, CutsceneFx& fx) {
    if (fx.kind != fx_core_break) {
        return false;
    }
    start_core(cutscene, fx);
    return true;
}

bool step_cutscene_core(Cutscene& cutscene, CutsceneFx& fx) {
    if (fx.kind != fx_core_break) {
        return false;
    }
    step_core(cutscene, fx);
    return true;
}

static int between_angle(int from, int to, float part) {
    return from + static_cast<int>(static_cast<float>(to_short(to - from)) * part);
}

// decomp2: fn_1_151BBC: the pieces (fn_1_151FD4), the sparks (fn_1_152A70), the shards (fn_1_152664)
void draw_cutscene_core(const Cutscene& cutscene, const CutsceneFx& fx, float part, Scene& scene) {
    if (fx.kind != fx_core_break) {
        return;
    }
    const CoreBreak& core = fx.core;
    for (const CorePiece& piece : core.pieces) {
        if (!piece.active || piece.model.id < 0) {
            continue;
        }
        Mtx place = translation(piece.last_pos + (piece.pos - piece.last_pos) * part);
        rotate_y(place, between_angle(piece.last_rot[1], piece.rot[1], part));
        rotate_x(place, between_angle(piece.last_rot[0], piece.rot[0], part));
        rotate_z(place, between_angle(piece.last_rot[2], piece.rot[2], part));
        translate(place, piece.model.centre * -1.0f);
        add_model(scene, piece.model.id, place, Sort::none);
    }
    const std::size_t glow_at = glow_model, shard_at = shard_model;
    if (cutscene.effect_models.size() <= std::max(glow_at, shard_at)) {
        return;
    }
    const PlaceModel glow = cutscene.effect_models[glow_at], shard_shape = cutscene.effect_models[shard_at];
    if (glow.id < 0 || glow.radius <= 0 || shard_shape.id < 0 || shard_shape.radius <= 0) {
        return;
    }
    for (const CoreSpark& spark : core.sparks) {
        if (spark.life == 0) {
            continue;
        }
        const float size = spark.size * (spark.last_alpha + (spark.alpha - spark.last_alpha) * part);
        Mtx place = translation(spark.pos);
        rotate_y(place, spark.rot_y);
        rotate_x(place, spark.rot_x);
        scale(place, Vec3{1, 1, 1} * (size / glow.radius));
        ModelDraw& draw = add_model(scene, glow.id, place, Sort::none);
        draw.colour = {1, 0.8f, 0.4f, 1};
        draw.depth_write = false;
    }
    for (const CoreShard& shard : core.shards) {
        if (!shard.active) {
            continue;
        }
        const Vec3 at = shard.last_pos + (shard.pos - shard.last_pos) * part + shard.jitter;
        Mtx place = translation(at);
        rotate_y(place, shard.rot_y);
        rotate_x(place, shard.rot_x);
        scale(place, Vec3{1, 1, 1} * (shard.size / shard_shape.radius));
        ModelDraw& draw = add_model(scene, shard_shape.id, place, Sort::none);
        draw.colour = {0.75f, 0.6f, 0.3f, 1};
        draw.depth_write = false;
        // the glow pulled toward the eye so the core doesn't cut it
        Vec3 seen = transform_point(scene.camera, at);
        if (seen.z >= 0) {
            continue;
        }
        float f;
        if (seen.z < -(0.2f + shard.size)) {
            f = (seen.z + shard.size) / seen.z;
            seen = {seen.x * f, seen.y * f, seen.z + shard.size};
        } else {
            f = -0.2f / seen.z;
            seen = {seen.x * f, seen.y * f, -0.2f};
        }
        Mtx in_view = translation(seen);
        scale(in_view, Vec3{1, 1, 1} * (f * shard.size / glow.radius));
        add_view_model(scene, glow.id, in_view).colour = {0.75f, 0.6f, 0.3f, 1};
    }
}
