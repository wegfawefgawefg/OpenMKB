// The shared emitter's kinds beyond the explosions: the attack's stars, the falling plane and the
// broken balloon's pieces, the whale's spray, the warning light, the rocket's burner, the charge and
// sphere, the crashed car's smoke and the falling bananas. decomp2: scnplay_fx.c fn_1_146784 ..
// fn_1_14BBD4
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "view/cutscene.hpp"

#include <cmath>

// decomp2: softFxNames
enum : int {
    fx_chara_attack = 10,
    fx_plane_fall = 14,
    fx_whale_splash = 20,
    fx_warn_light = 22,
    fx_rocket_burner = 31,
    fx_charge = 32,
    fx_sphere = 34,
    fx_car_crash = 38,
    fx_banana_fall = 40,
};

// efcmdl.gma's
static constexpr int flare_model = 2;
static constexpr int smoke_picture_model = 21;
static constexpr int smoke_model = 24;

// common's bananas: a bunch and one. decomp2: commonGma->modelEntries[65], [68]
static constexpr int banana_bunch_model = 65;
static constexpr int banana_model = 68;

// decomp2: lbl_1_data_702FC, lbl_1_data_7033C: the stage's broken shell and frame pieces
static const char* const shell_pieces[6] = {"BROKEN_GAWA_A", "BROKEN_GAWA_B", "BROKEN_GAWA_C",
                                            "BROKEN_GAWA_D", "BROKEN_GAWA_E", "BROKEN_GAWA_F"};
static const char* const frame_pieces[2] = {"BROKEN_TEKKOTU_A", "BROKEN_TEKKOTU_B"};

static int random_turn(Cutscene& cutscene) {
    return (cutscene_random(cutscene) & 0x7FFF) - 0x7FFF;
}

static float around(Cutscene& cutscene, float range) {
    return range * (cutscene_random_part(cutscene) - 0.5f);
}

static int to_short(float value) {
    return static_cast<std::int16_t>(static_cast<int>(value));
}

// what inverse_vector gives for a sized place, back to its true inverse
static float unsize(const Mtx& place) {
    const float size = place.m[0][0] * place.m[0][0] + place.m[1][0] * place.m[1][0] + place.m[2][0] * place.m[2][0];
    return size > 0 ? 1 / size : 1;
}

// the m with place x m = to
static Mtx relative_to(const Mtx& place, const Mtx& to) {
    const float k = unsize(place);
    Mtx m = identity();
    for (int column = 0; column < 4; ++column) {
        const Vec3 axis = {to.m[0][column], to.m[1][column], to.m[2][column]};
        const Vec3 back = column == 3 ? inverse_point(place, axis) : inverse_vector(place, axis);
        m.m[0][column] = k * back.x;
        m.m[1][column] = k * back.y;
        m.m[2][column] = k * back.z;
    }
    return m;
}

// the object's model and its size, as model->scale.x has it
static PlaceModel object_model(const Cutscene& cutscene, const CutsceneFx& fx) {
    if (fx.target < 0) {
        return {};
    }
    return find_scene_model(cutscene, cutscene_scene(cutscene).objects[static_cast<std::size_t>(fx.target)].name);
}

// decomp2: mathutil_vec_to_euler
static void way_to_turn(Vec3 v, int& turn_y, int& turn_x) {
    turn_y = arc_tangent(v.x, v.z);
    turn_x = arc_tangent(-v.y, square_root(v.x * v.x + v.z * v.z));
}

// decomp2: fn_1_146784: 18 stars in a ring round the way it moves, flung out (CHARAATTACK)
static void attack_stars(Cutscene& cutscene, CutsceneFx& fx, float size) {
    if (fx.state != 0) {
        return;
    }
    // the original never leaves state 0: a ring each frame
    int turn_y = 0, turn_x = 0;
    way_to_turn(fx.vel, turn_y, turn_x);
    Mtx ring = translation(fx.pos);
    rotate_y(ring, turn_y);
    rotate_x(ring, turn_x);
    rotate_z(ring, cutscene_random(cutscene) & 0x7FFF);
    for (int i = 18; i > 0; --i) {
        Mtx at = ring;
        rotate_z(at, (i << 16) / 18);
        CutsceneParticle star;
        star.type = colistar_particle;
        star.pos = transform_point(at, {0, 0.5f * size, 0});
        star.vel = transform_vector(at, {0, size * (0.1f + 0.05f * cutscene_random_part(cutscene)), 0});
        star.scale.y = size;
        add_cutscene_particle(cutscene, star);
    }
}

// decomp2: fn_1_14695C: the warning light's turning glow, once (WARN_LIGHT, ET_TMP026 drawn as 004)
static void warn_light(Cutscene& cutscene, CutsceneFx& fx, float size) {
    if (fx.state != 0) {
        return;
    }
    fx.state = 1;
    CutsceneParticle glow;
    glow.type = 4;
    glow.follow = fx.target;
    glow.bound_to = fx.owner;
    glow.rot[1] = 0x4000;
    glow.spin_y = 0x400;
    glow.scale.x = 3 * size;
    glow.tint = {1.6f, 0.85f, 0.8f};
    add_cutscene_particle(cutscene, glow);
}

// a piece of the stage's broken set by name, with where its middle is
static bool broken_piece(const Cutscene& cutscene, const char* name, PlaceModel& piece) {
    piece = find_scene_model(cutscene, name);
    return piece.id >= 0;
}

// the way from `from` to where the object puts the piece's middle, one long
static Vec3 piece_way(const Mtx& place, const PlaceModel& piece, Vec3 from) {
    Vec3 way = transform_point(place, piece.centre) - from;
    normalize(way);
    return way;
}

// a random way, one long. decomp2: rotate_y, rotate_x of rand, then (0, 0, -1)
static Vec3 random_way(Cutscene& cutscene) {
    Mtx turn = identity();
    rotate_y(turn, random_turn(cutscene));
    rotate_x(turn, random_turn(cutscene));
    return transform_vector(turn, {0, 0, -1});
}

static void set_piece(CutsceneParticle& piece, const PlaceModel& model, Angles turn) {
    piece.type = 9;
    piece.model = model.id;
    piece.centre = model.centre;
    piece.radius = model.radius;
    piece.rot[0] = turn.x;
    piece.rot[1] = turn.y;
    piece.rot[2] = turn.z;
}

// decomp2: fn_1_147290: the object blown apart: each shell piece once, then 48 shell and frame
// pieces at random (BIGEXP in motion set 2)
void break_emitter_model(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    if (fx.target < 0) {
        return;
    }
    const Mtx place = cutscene_joint_place(cutscene, fx.target, frame);
    const Vec3 centre = transform_point(place, {0, 0, 0});
    const Angles turn = to_angles(place);
    const float size = object_model(cutscene, fx).id >= 0 ? cutscene_emitter_size(cutscene, fx, frame) : 1.0f;
    PlaceModel model;
    for (const char* name : shell_pieces) {
        if (!broken_piece(cutscene, name, model)) {
            continue;
        }
        CutsceneParticle piece;
        set_piece(piece, model, turn);
        piece.pos = centre;
        piece.vel = fx.vel;
        piece.scale = {size, size, size};
        const Vec3 way = piece_way(place, model, fx.pos);
        piece.normal = way;
        piece.surface = {0.98f, 0.98f, 0.9f};
        const float f = 1 + 9 * cutscene_random_part(cutscene);
        piece.vel = piece.vel + way * f;
        piece.spin_x = static_cast<int>(around(cutscene, 512));
        piece.spin_y = static_cast<int>(around(cutscene, 512));
        piece.spin = static_cast<int>(around(cutscene, 512));
        piece.countdown = static_cast<int>(7.5f * cutscene_random_part(cutscene));
        const float bright = 1 + 0.2f * cutscene_random_part(cutscene);
        piece.tint = {bright, 0.8f * bright, 0.4f * bright};
        add_cutscene_particle(cutscene, piece);
    }
    for (int i = 48; i > 0; --i) {
        const bool shell = (i & 1) == 0;
        const char* name = shell ? shell_pieces[(cutscene_random(cutscene) & 0x7FFF) % 6]
                                 : frame_pieces[(cutscene_random(cutscene) & 0x7FFF) % 2];
        if (!broken_piece(cutscene, name, model)) {
            continue;
        }
        CutsceneParticle piece;
        set_piece(piece, model, turn);
        piece.pos = shell ? centre : fx.pos;
        piece.vel = fx.vel;
        const float f = 0.2f + 0.8f * cutscene_random_part(cutscene);
        piece.scale = {size * f, size * f, size * f};
        Vec3 way;
        if (shell) {
            way = piece_way(place, model, fx.pos);
            piece.surface = {0.98f, 0.98f, 0.9f};
        } else {
            way = random_way(cutscene);
            piece.surface = {0.98f, 0.98f, 0.98f};
        }
        piece.normal = way;
        const float push = 5 + 27 * cutscene_random_part(cutscene);
        piece.vel = piece.vel + Vec3{push * way.x, push * std::fabs(way.y), push * way.z};
        const float spin = 512.0f / piece.scale.x;
        piece.spin_x = static_cast<int>(around(cutscene, spin));
        piece.spin_y = static_cast<int>(around(cutscene, spin));
        piece.spin = static_cast<int>(around(cutscene, spin));
        piece.countdown = static_cast<int>(60.0f * (0.25f + 0.5f * cutscene_random_part(cutscene)));
        const float bright = 1 + 0.5f * cutscene_random_part(cutscene);
        piece.tint = {bright, 0.8f * bright, 0.4f * bright};
        piece.strength = 1;
        add_cutscene_particle(cutscene, piece);
    }
}

// one piece of the falling plane, at `pos` going `vel`, its way out of the middle or at random
static CutsceneParticle plane_piece(Cutscene& cutscene, const CutsceneFx& fx, const Mtx& place, Vec3 centre,
                                    const PlaceModel& model, bool shell, float size, Angles turn) {
    CutsceneParticle piece;
    set_piece(piece, model, turn);
    piece.timer = static_cast<int>(60.0f * (1.5f + cutscene_random_part(cutscene)));
    const float f = 0.2f + 0.8f * cutscene_random_part(cutscene);
    piece.scale = {size * f, size * f, size * f};
    (void)fx;
    if (shell) {
        piece.normal = piece_way(place, model, centre);
        piece.surface = {0.99f, 0.99f, 0.96f};
    } else {
        piece.normal = random_way(cutscene);
        piece.surface = {0.99f, 0.99f, 0.99f};
    }
    return piece;
}

static void plane_piece_look(Cutscene& cutscene, CutsceneParticle& piece) {
    const float spin = 128.0f / piece.scale.x;
    piece.spin_x = static_cast<int>(around(cutscene, spin));
    piece.spin_y = static_cast<int>(around(cutscene, spin));
    piece.spin = static_cast<int>(around(cutscene, spin));
    piece.countdown = static_cast<int>(60.0f * (0.01f + 0.1f * cutscene_random_part(cutscene)));
    const float bright = 0.5f + 0.25f * cutscene_random_part(cutscene);
    piece.tint = {bright, 0.8f * bright, 0.4f * bright};
}

// decomp2: fn_1_147B5C: four smoking points flung off, 32-39 pieces round it at once, then a piece
// every 0-3 frames that keeps the object's motion (PLANEFALL)
static void plane_fall(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    if (fx.target < 0) {
        return;
    }
    const Mtx place = cutscene_joint_place(cutscene, fx.target, frame);
    const Vec3 centre = transform_point(place, {0, 0, 0});
    const Angles turn = to_angles(place);
    const PlaceModel own = object_model(cutscene, fx);
    const float size = cutscene_emitter_size(cutscene, fx, frame);
    PlaceModel model;
    const auto pick = [&](bool& shell) {
        shell = (cutscene_random(cutscene) & 1) == 0; // decomp2: rand() & 1 picks the frame
        const char* name = shell ? shell_pieces[(cutscene_random(cutscene) & 0x7FFF) % 6]
                                 : frame_pieces[(cutscene_random(cutscene) & 0x7FFF) % 2];
        return broken_piece(cutscene, name, model);
    };
    if (fx.state == 0) {
        fx.state = 1;
        fx.timer = 0;
        if (own.id >= 0) {
            CutsceneParticle smoke;
            smoke.type = 5;
            smoke.follow = fx.target;
            smoke.pos = fx.pos;
            smoke.vel = fx.vel;
            smoke.rot[0] = random_turn(cutscene);
            smoke.rot[1] = random_turn(cutscene);
            smoke.spin_x = static_cast<int>(around(cutscene, 1092.2667f));
            smoke.spin_y = static_cast<int>(around(cutscene, 2184.5334f));
            for (int i = 4; i > 0; --i) {
                smoke.timer = static_cast<int>(60.0f * (1 + 1.5f * cutscene_random_part(cutscene)));
                Mtx at = translation({0, 100, 0});
                scale(at, {0.5f, 0.5f, 1});
                rotate_y(at, random_turn(cutscene));
                rotate_x(at, random_turn(cutscene));
                smoke.grow = transform_point(at, {0, 0, 250});
                smoke.scale.y = 10 + 30 * cutscene_random_part(cutscene);
                smoke.tint = {1, 0.8f, 0.3f};
                add_cutscene_particle(cutscene, smoke);
            }
        }
        for (int i = (cutscene_random(cutscene) & 7) + 32; i > 0; --i) {
            bool shell = false;
            if (!pick(shell)) {
                continue;
            }
            const int life = static_cast<int>(60.0f * (1.5f + cutscene_random_part(cutscene)));
            Mtx turned = identity();
            rotate_y(turned, random_turn(cutscene));
            rotate_x(turned, random_turn(cutscene));
            const Vec3 out = transform_vector(turned, {0, 0, 200 + 600 * cutscene_random_part(cutscene)});
            rotate_y(turned, static_cast<int>(around(cutscene, 8192)));
            const Vec3 push = transform_vector(turned, {0, 0, 1 + 40 * cutscene_random_part(cutscene)});
            CutsceneParticle piece = plane_piece(cutscene, fx, place, centre, model, shell, size, turn);
            piece.timer = life;
            piece.pos = fx.pos + out;
            piece.vel = fx.vel + push;
            plane_piece_look(cutscene, piece);
            add_cutscene_particle(cutscene, piece);
        }
    }
    fx.timer -= 1;
    if (fx.timer >= 0) {
        return;
    }
    fx.timer = cutscene_random(cutscene) & 3;
    bool shell = false;
    if (!pick(shell)) {
        return;
    }
    CutsceneParticle piece = plane_piece(cutscene, fx, place, centre, model, shell, size, turn);
    piece.pos = fx.pos;
    const Vec3 way = piece.normal;
    const float f = 5 + 27 * cutscene_random_part(cutscene);
    piece.vel = fx.vel + Vec3{f * way.x, f * std::fabs(way.y), f * way.z};
    // what the object's own motion since the last step does to the piece's middle
    // decomp2: (prevMtx x the inverse of mtx) on the middle plus the push
    const Mtx last = cutscene_joint_place(cutscene, fx.target, frame - 1);
    const Vec3 local = model.centre + piece.vel;
    piece.vel = piece.vel + (local - transform_vector(last, inverse_vector(place, local) * unsize(place)));
    piece.pos = piece.pos + piece.vel;
    plane_piece_look(cutscene, piece);
    add_cutscene_particle(cutscene, piece);
}

// decomp2: fn_1_14B19C: spray off the whale's blowhole (or the object), more as it ramps up
// (WHA_SPLASH)
static void whale_splash(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    if (cutscene.effect_first < 0 || fx.target < 0) {
        return;
    }
    float size = 1;
    Vec3 pos = fx.pos;
    Mtx place;
    const CutsceneObject& object = cutscene.objects[static_cast<std::size_t>(fx.target)];
    if (cutscene_ape_place(cutscene, fx.target, frame, place, &size)) {
        const CutsceneCharacter& character = cutscene.characters[static_cast<std::size_t>(object.character)];
        if (character.chara == 14) {
            // decomp2: joint 3's matrix taken twice, then the hole's place on it
            const Ape& ape = cutscene.apes[static_cast<std::size_t>(object.ape)];
            const Mtx neck = ape_bone_place(ape, place, 3, 1);
            const Mtx twice = multiply(neck, relative_to(place, neck));
            pos = transform_point(twice, {-0.2f, 0.45f, -0.78f});
        }
    } else {
        size = cutscene_emitter_size(cutscene, fx, frame);
    }
    fx.state = 1;
    fx.ramp += 0.1f * (1 - fx.ramp);
    CutsceneParticle spray;
    spray.type = 21;
    spray.model = cutscene.effect_first + smoke_model;
    spray.timer = static_cast<int>(60.0f * (fx.ramp * (0.65f + 0.1f * cutscene_random_part(cutscene))));
    spray.pos = pos;
    const float f = 0.2f * size;
    spray.vel.x = fx.vel.x + f * (0.1f * (cutscene_random_part(cutscene) - 0.5f));
    spray.vel.y = fx.vel.y + f * (0.8f + 0.4f * cutscene_random_part(cutscene));
    spray.vel.z = fx.vel.z + f * (0.1f * (cutscene_random_part(cutscene) - 0.5f));
    spray.scale.x = size * (0.2f * (1 + cutscene_random_part(cutscene)));
    spray.scale.z = size;
    spray.rot[2] = to_short(65536.0f * (cutscene_random_part(cutscene) - 0.5f));
    spray.spin = static_cast<int>(around(cutscene, 512));
    spray.strength = cutscene_random_part(cutscene);
    if (spray.timer > 0) {
        add_cutscene_particle(cutscene, spray);
    }
}

// decomp2: fn_1_149B98: the rocket's burner glow on the object, once (ROCKETBUNER)
static void rocket_burner(Cutscene& cutscene, CutsceneFx& fx, float size) {
    if (fx.state != 0) {
        return;
    }
    fx.state = 1;
    CutsceneParticle burner;
    burner.type = 17;
    burner.follow = fx.target;
    burner.bound_to = fx.owner;
    burner.pos = fx.pos;
    burner.vel = fx.vel;
    burner.scale.y = 2.5f * size;
    burner.tint = {1, 0.9f, 0.4f};
    add_cutscene_particle(cutscene, burner);
}

// decomp2: fn_1_14BAAC (ECHARGE, ET_TMP024) and fn_1_14BBD4 (ESPHERE, ET_TMP027): once
static void charge(Cutscene& cutscene, CutsceneFx& fx, float size, int type) {
    if (fx.state != 0 || cutscene.effect_first < 0) {
        return;
    }
    fx.state = 1;
    CutsceneParticle glow;
    glow.type = type;
    glow.model = cutscene.effect_first + flare_model;
    glow.scale.x = 5 * size;
    glow.pos = fx.pos;
    glow.vel = fx.vel;
    glow.tint = {0.8f, 1, 0.7f};
    add_cutscene_particle(cutscene, glow);
}

// decomp2: fn_1_14B608: smoke off the crashed car, thick at first and thinning as the ramp nears 1;
// the part of a puff left over goes on to the next step (MADCRASH)
static void car_crash(Cutscene& cutscene, CutsceneFx& fx, float size) {
    if (cutscene.effect_first < 0) {
        return;
    }
    fx.state = 1;
    fx.ramp += 0.025f * (1 - fx.ramp);
    const float ramp = fx.ramp;
    float n = 0.5f + (fx.size + 4 * (1 - ramp));
    if (n > 1) {
        CutsceneParticle puff;
        puff.type = 23;
        puff.model = cutscene.effect_first + smoke_picture_model;
        for (; n > 1; n -= 1) {
            puff.timer = static_cast<int>(60.0f * (0.65f + 0.2f * cutscene_random_part(cutscene)));
            puff.pos = fx.pos;
            puff.pos.x += cutscene_random_part(cutscene) - 0.5f;
            puff.pos.z += cutscene_random_part(cutscene) - 0.5f;
            const float f = 0.3f * ((1 - 0.9f * ramp) * size);
            puff.vel.x = fx.vel.x + f * (0.8f * (cutscene_random_part(cutscene) - 0.5f));
            puff.vel.y = fx.vel.y + f * (0.2f + cutscene_random_part(cutscene));
            puff.vel.z = fx.vel.z + f * (0.8f * (cutscene_random_part(cutscene) - 0.5f));
            puff.scale.x = size * (0.4f * (0.25f + cutscene_random_part(cutscene)));
            puff.scale.y = puff.scale.x * (0.05f * cutscene_random_part(cutscene));
            puff.scale.z = size;
            puff.rot[2] = to_short(65536.0f * (cutscene_random_part(cutscene) - 0.5f));
            puff.spin = static_cast<int>(around(cutscene, 512));
            puff.strength = (1 - ramp) * (0.5f + 0.5f * cutscene_random_part(cutscene));
            add_cutscene_particle(cutscene, puff);
        }
    }
    fx.size = n; // the puff left over. decomp2: unk94
}

// a banana or bunch tumbling down to the floor under the emitter
static CutsceneParticle banana(Cutscene& cutscene, int which, float floor_y, Vec3 floor_normal) {
    CutsceneParticle fruit;
    fruit.type = 19;
    const PlaceModel model = common_model(cutscene, which);
    fruit.model = model.id;
    fruit.centre = model.centre;
    fruit.radius = model.radius;
    fruit.surface = {0, floor_y, 0};
    fruit.normal = floor_normal;
    return fruit;
}

// decomp2: fn_1_149FF0: two twinkles as it goes; 48 frames on, two rings of 48 bananas burst out,
// then one more every frame after 30 (BANANA_FALL)
static void banana_fall(Cutscene& cutscene, CutsceneFx& fx, float size) {
    const Vec3 pos = fx.pos, vel = fx.vel;
    const auto floor = [&](Vec3& normal) {
        FloorHit hit{};
        if (!cutscene_floor_under(cutscene, pos, hit)) {
            normal = {0, 1, 0};
            return -20000.0f;
        }
        normal = hit.normal;
        return hit.pos.y;
    };
    if (fx.state == 0) {
        fx.state = 1;
        CutsceneParticle twinkle;
        twinkle.type = 14;
        for (int i = 2; i > 0; --i) {
            twinkle.timer = static_cast<int>(60.0f * (0.5f + 0.25f * cutscene_random_part(cutscene)));
            twinkle.pos = pos;
            twinkle.vel = vel * 0.5f;
            twinkle.scale = {0, size * (0.5f + 0.1f * cutscene_random_part(cutscene)), 0.5f * size};
            twinkle.rot[2] = random_turn(cutscene);
            twinkle.spin = static_cast<int>(1092.2667f * (1 + 0.5f * cutscene_random_part(cutscene)));
            if (i & 1) {
                twinkle.spin = -twinkle.spin;
            }
            twinkle.star_turn = random_turn(cutscene);
            twinkle.grow = {1, 0.8f + 0.2f * cutscene_random_part(cutscene), 1};
            const float f = cutscene_random_part(cutscene);
            twinkle.tint = {1, 0.9f + 0.1f * f, 0.125f + 0.5f * f};
            add_cutscene_particle(cutscene, twinkle);
        }
        fx.timer = 48;
    }
    if (fx.state == 1) {
        fx.timer -= 1;
        if (fx.timer > 0) {
            return;
        }
        fx.state = 2;
        Vec3 normal;
        const float floor_y = floor(normal);
        Mtx ring = identity();
        rotate_y(ring, random_turn(cutscene));
        rotate_x(ring, random_turn(cutscene));
        rotate_z(ring, random_turn(cutscene));
        for (int pass = 0; pass < 2; ++pass) {
            if (pass == 1) {
                rotate_x(ring, 0x4000);
            }
            for (int i = 48; i > 0; --i) {
                Mtx at = ring;
                rotate_y(at, (i << 16) / 48);
                const float f = pass == 0 ? 0.8f + 0.2f * cutscene_random_part(cutscene)
                                          : 0.4f + 0.1f * cutscene_random_part(cutscene);
                const Vec3 out = transform_vector(at, {size * f, 0, 0});
                CutsceneParticle fruit = banana(cutscene, pass == 0 ? banana_model : banana_bunch_model, floor_y, normal);
                fruit.pos = pos;
                fruit.vel = vel * 0.5f + out;
                fruit.grow_speed = {0, size * (-0.008f * (0.8f + 0.4f * cutscene_random_part(cutscene))), 0};
                fruit.scale.y = size * (1.5f + cutscene_random_part(cutscene));
                fruit.rot[0] = random_turn(cutscene);
                fruit.rot[1] = random_turn(cutscene);
                fruit.rot[2] = random_turn(cutscene);
                fruit.spin_x = static_cast<int>(around(cutscene, 8192));
                fruit.spin_y = static_cast<int>(around(cutscene, 4096));
                fruit.spin = static_cast<int>(around(cutscene, 2048));
                if (fruit.model >= 0) {
                    add_cutscene_particle(cutscene, fruit);
                }
            }
        }
        fx.timer = 30;
        return;
    }
    if (fx.timer > 0) {
        fx.timer -= 1;
        return;
    }
    Vec3 normal;
    const float floor_y = floor(normal);
    CutsceneParticle fruit =
        banana(cutscene, (cutscene_random(cutscene) & 1) ? banana_bunch_model : banana_model, floor_y, normal);
    Vec3 way = {cutscene_random_part(cutscene) - 0.5f, cutscene_random_part(cutscene) - 0.5f,
                cutscene_random_part(cutscene) - 0.5f};
    way = with_length(way, size * (32 * cutscene_random_part(cutscene)));
    fruit.pos = pos + way;
    normalize(way);
    fruit.vel = vel * 0.5f + way * (0.4f * size);
    fruit.scale.y = size * (1 + 2.5f * cutscene_random_part(cutscene));
    fruit.grow_speed = {0, size * (-0.008f * (0.9f + 0.2f * cutscene_random_part(cutscene))), 0};
    fruit.rot[0] = random_turn(cutscene);
    fruit.rot[1] = random_turn(cutscene);
    fruit.rot[2] = random_turn(cutscene);
    fruit.spin_x = static_cast<int>(around(cutscene, 3072));
    fruit.spin_y = static_cast<int>(around(cutscene, 1536));
    fruit.spin = static_cast<int>(around(cutscene, 768));
    if (fruit.model >= 0) {
        add_cutscene_particle(cutscene, fruit);
    }
}

void step_emitter_fx3(Cutscene& cutscene, CutsceneFx& fx, float frame) {
    if (fx.target < 0) {
        return;
    }
    const float size = cutscene_emitter_size(cutscene, fx, frame);
    switch (fx.kind) {
    case fx_chara_attack:
        attack_stars(cutscene, fx, size);
        break;
    case fx_plane_fall:
        plane_fall(cutscene, fx, frame);
        break;
    case fx_whale_splash:
        whale_splash(cutscene, fx, frame);
        break;
    case fx_warn_light:
        warn_light(cutscene, fx, size);
        break;
    case fx_rocket_burner:
        rocket_burner(cutscene, fx, size);
        break;
    case fx_charge:
        charge(cutscene, fx, size, 24);
        break;
    case fx_sphere:
        charge(cutscene, fx, size, 27);
        break;
    case fx_car_crash:
        car_crash(cutscene, fx, size);
        break;
    case fx_banana_fall:
        banana_fall(cutscene, fx, size);
        break;
    default:
        break;
    }
}
