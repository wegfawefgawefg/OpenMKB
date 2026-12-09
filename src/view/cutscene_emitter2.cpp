// The shared emitter's explosions and the rest of its kinds: the bomb's fuse and fire, the big
// blasts, the stars left behind. decomp2: scnplay_fx.c fn_1_146A60 .. fn_1_149CE4
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/cutscene.hpp"

#include <cstdlib>

// decomp2: softFxNames
enum : int {
    fx_bomb_fly = 11,
    fx_bomb_fire = 12,
    fx_big_blast = 13,
    fx_gear_blast = 29,
    fx_goodbye_star = 37,
};

// efcmdl.gma's
static constexpr int flare_model = 2;
static constexpr int fire_glow_model = 5;
static constexpr int blast_glow_model = 8;
static constexpr int fire_shape_model = 15;
static constexpr int gear_fire_model = 18;

// decomp2: (rand() & 0x7FFF) - 0x7FFF
static int random_turn(Cutscene& cutscene) {
    return (cutscene_random(cutscene) & 0x7FFF) - 0x7FFF;
}

// decomp2: 1092.2667f * (RAND_FLOAT() - 0.5f): up to 3 degrees a frame either way
static int random_spin(Cutscene& cutscene, float range) {
    return static_cast<int>(range * (cutscene_random_part(cutscene) - 0.5f));
}

// decomp2: fn_1_146A60: the flying bomb's fuse, a point on it leaving smoke while it lasts (BOMFLY)
static void bomb_fly(Cutscene& cutscene, CutsceneFx& fx) {
    if (fx.state != 0) {
        return;
    }
    fx.state = 1;
    CutsceneParticle fuse;
    fuse.type = 5;
    fuse.follow = fx.target;
    fuse.bound_to = fx.owner;
    fuse.pos = fx.pos;
    fuse.vel = fx.vel;
    fuse.rot[0] = random_turn(cutscene);
    fuse.rot[1] = random_turn(cutscene);
    fuse.spin_x = random_spin(cutscene, 1092.2667f);
    fuse.spin_y = random_spin(cutscene, 2184.5334f);
    fuse.grow = {0, 5.25f, 0};
    fuse.scale.y = 5;
    fuse.tint = {1, 0.8f, 0.3f};
    add_cutscene_particle(cutscene, fuse);
}

// decomp2: fn_1_146C5C: a glow and two flames on the object, once (BOMFIRE)
static void bomb_fire(Cutscene& cutscene, CutsceneFx& fx, float size) {
    if (fx.state != 0 || cutscene.effect_first < 0) {
        return;
    }
    fx.state = 1;
    CutsceneParticle fire;
    fire.type = 7;
    fire.model = cutscene.effect_first + fire_glow_model;
    fire.pos = fx.pos;
    fire.scale.x = 5 * size;
    fire.scale.y = fire.scale.x * (0.1f + 0.2f * cutscene_random_part(cutscene));
    fire.tint = {0.75f, 0.7125f, 0.525f};
    add_cutscene_particle(cutscene, fire);
    fire.type = 8;
    for (int i = 0; i < 2; ++i) {
        fire.model = cutscene.effect_first + fire_shape_model;
        fire.rot[0] = random_turn(cutscene);
        fire.rot[1] = random_turn(cutscene);
        fire.rot[2] = random_turn(cutscene);
        fire.spin = random_spin(cutscene, 1092.2667f);
        fire.scale.x = size * (2 * (1 + 0.4f * cutscene_random_part(cutscene)));
        fire.scale.y = fire.scale.x * (0.75f + 0.75f * cutscene_random_part(cutscene));
        const float bright = 0.25f + 0.25f * cutscene_random_part(cutscene);
        fire.tint = {bright, 0.95f * bright, 0.7f * bright};
        add_cutscene_particle(cutscene, fire);
    }
}

// decomp2: fn_1_146F78: a flare, then each frame a smoking piece flung out (BIGEXP). Motion set
// 2 also breaks its model apart (the stage's BROKEN_ pieces)
static void big_blast(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    if (cutscene.effect_first < 0) {
        return;
    }
    const float size = cutscene_scene(cutscene).ape_scene == 10 ? 0.08f : 1.0f;
    if (fx.state == 0) {
        fx.state = 1;
        if (cutscene_scene(cutscene).ape_scene == 2) {
            break_emitter_model(cutscene, fx, frame);
        }
        CutsceneParticle flare;
        flare.type = 10;
        flare.model = cutscene.effect_first + flare_model;
        flare.pos = fx.pos;
        flare.vel = fx.vel;
        flare.scale.y = 3;
        flare.tint = {0.9f, 0.71999997f, 0.27f};
        add_cutscene_particle(cutscene, flare);
    }
    CutsceneParticle piece;
    piece.type = 5;
    piece.timer = 60;
    piece.pos = fx.pos;
    const float spread = 60 * size;
    piece.vel = fx.vel;
    piece.vel.x += spread * (cutscene_random_part(cutscene) - 0.5f);
    piece.vel.y += spread * (cutscene_random_part(cutscene) - 0.5f);
    piece.vel.z += spread * (cutscene_random_part(cutscene) - 0.5f);
    piece.scale.y = size * (25 * (0.5f + cutscene_random_part(cutscene)));
    piece.tint = {1, 0.8f, 0.3f};
    add_cutscene_particle(cutscene, piece);
}

// decomp2: fn_1_1490B0: a flare, then every few frames a fire glow, a flame and a smoking piece
// somewhere in a 150 box, the piece flung away from the middle as seen, faster as the scene goes
// on (GEARBIGEXP)
static void gear_blast(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    if (cutscene.effect_first < 0) {
        return;
    }
    const float model_size = fx.target >= 0 ? cutscene_emitter_size(cutscene, fx, frame) : 1.0f;
    const bool small = cutscene_scene(cutscene).ape_scene == 10;
    const float size = small ? 0.3f : model_size, spark_size = small ? 0.15f : model_size;
    const int every = small ? 6 : 4;
    const float length_frames = static_cast<float>(std::max(cutscene_scene(cutscene).length, 1));
    if (fx.state == 0) {
        fx.state = 1;
        fx.ramp = static_cast<float>(cutscene.frame) / length_frames;
        CutsceneParticle flare;
        flare.type = 10;
        flare.model = cutscene.effect_first + flare_model;
        flare.pos = fx.pos;
        flare.vel = fx.vel;
        flare.scale.y = 4 * model_size;
        flare.tint = {1, 0.8f, 0.3f};
        add_cutscene_particle(cutscene, flare);
    }
    const float progress = (static_cast<float>(cutscene.frame) / length_frames - fx.ramp) / (1 - fx.ramp);
    if (cutscene.age % every != 0) {
        return;
    }
    CutsceneParticle glow;
    glow.type = 7;
    glow.model = cutscene.effect_first + blast_glow_model;
    float f = 150 * size;
    Vec3 at = fx.pos;
    at.x += f * (cutscene_random_part(cutscene) - 0.5f);
    at.y += f * (cutscene_random_part(cutscene) - 0.5f);
    at.z += f * (cutscene_random_part(cutscene) - 0.5f);
    glow.pos = at;
    glow.scale.x = 0.5f * size;
    glow.scale.y = glow.scale.x * (0.1f + 0.2f * cutscene_random_part(cutscene));
    f = 1.5f + 0.5f * cutscene_random_part(cutscene);
    glow.tint = {f, 0.8f * f, 0.5f * f};
    add_cutscene_particle(cutscene, glow);

    CutsceneParticle flame = glow;
    flame.type = 8;
    flame.model = cutscene.effect_first + gear_fire_model;
    flame.rot[0] = random_turn(cutscene);
    flame.rot[1] = random_turn(cutscene);
    flame.rot[2] = random_turn(cutscene);
    flame.spin = random_spin(cutscene, 1092.2667f);
    flame.scale.x = size * (0.2f * (1 + 0.4f * cutscene_random_part(cutscene)));
    flame.scale.y = flame.scale.x * (1.5f + 1.5f * cutscene_random_part(cutscene));
    f = 1 + 0.5f * cutscene_random_part(cutscene);
    flame.tint = {f, 0.95f * f, 0.5f * f};
    add_cutscene_particle(cutscene, flame);

    CutsceneParticle piece = flame;
    piece.type = 5;
    piece.model = -1;
    piece.timer = static_cast<int>(60.0f * (0.5f + 0.5f * cutscene_random_part(cutscene)));
    piece.scale.y = spark_size * (8 * (0.05f + cutscene_random_part(cutscene)));
    // a way out from the middle of the screen, turned up to 34 degrees either side
    Vec3 seen = transform_point(cutscene.step_to, piece.pos);
    f = piece.scale.y * (2 + 10 * cutscene_random_part(cutscene));
    seen.z = 0;
    const float flat = length(seen);
    if (flat > 0) {
        seen = seen * (f / flat);
    }
    Mtx turn = identity();
    rotate_z(turn, static_cast<int>(12288.0f * (cutscene_random_part(cutscene) - 0.5f)));
    seen = transform_vector(turn, seen);
    Vec3 way = inverse_point(cutscene.step_to, seen) - piece.pos;
    normalize(way);
    f = 0.1f * piece.scale.y + (2 + 30 * progress) * spark_size * (0.5f + 0.5f * cutscene_random_part(cutscene));
    piece.vel = piece.vel + way * f;
    piece.tint = {1, 0.8f, 0.3f};
    add_cutscene_particle(cutscene, piece);
}

// decomp2: fn_1_149CE4: two sparkles left as it goes, turning opposite ways (GOODBY_STAR)
static void goodbye_star(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    if (fx.state != 0) {
        return;
    }
    fx.state = 1;
    const float size = cutscene_emitter_size(cutscene, fx, frame);
    for (int i = 2; i > 0; --i) {
        CutsceneParticle star;
        star.type = 14;
        star.timer = static_cast<int>(60.0f * (0.5f + 0.25f * cutscene_random_part(cutscene)));
        star.pos = fx.pos;
        star.vel = fx.vel * 0.5f;
        star.scale = {0, size * (0.25f + 0.05f * cutscene_random_part(cutscene)), 0.5f * size};
        star.rot[2] = random_turn(cutscene);
        star.spin = static_cast<int>(1092.2667f * (1 + 0.5f * cutscene_random_part(cutscene)));
        if (i & 1) {
            star.spin = -star.spin;
        }
        star.star_turn = random_turn(cutscene);
        star.grow = {1, 0.8f + 0.2f * cutscene_random_part(cutscene), 1};
        const float f = cutscene_random_part(cutscene);
        star.tint = {1, 0.5f + 0.5f * f, 0.5f + 0.5f * f};
        add_cutscene_particle(cutscene, star);
    }
}

void step_emitter_fx2(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    switch (fx.kind) {
    case fx_bomb_fly:
        bomb_fly(cutscene, fx);
        break;
    case fx_bomb_fire:
        bomb_fire(cutscene, fx, fx.target >= 0 ? cutscene_emitter_size(cutscene, fx, frame) : 1.0f);
        break;
    case fx_big_blast:
        big_blast(cutscene, fx, frame);
        break;
    case fx_gear_blast:
        gear_blast(cutscene, fx, frame);
        break;
    case fx_goodbye_star:
        goodbye_star(cutscene, fx, frame);
        break;
    default:
        step_emitter_fx3(cutscene, fx, frame);
        break;
    }
}
