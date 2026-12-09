// Game 1's ending's smaller things: the ball breaking into its two halves round the monkey after
// Advanced. decomp: ending.c ending_state_advanced_intro_main (ET_ENDING_BALLFRAG),
// ending_dialogue.c effect_ending_ballfrag_main, ballfrag_draw_func
#include "math/mtx.hpp"
#include "math/trig.hpp"

#include <algorithm>
#include <iterator>
#include "view/ending_view.hpp"

static float piece_rand(EndingView& view) {
    view.seed = view.seed * 0x41C64E6Du + 0x3039u;
    return static_cast<float>((view.seed >> 16) & 0x7FFF) / 32767.0f;
}

static Mtx piece_turn(Vec3 turn) {
    Mtx m = identity();
    rotate_y(m, static_cast<int>(turn.y));
    rotate_x(m, static_cast<int>(turn.x));
    rotate_z(m, static_cast<int>(turn.z));
    return m;
}

// the two halves fly apart along the ball's own z: the clear one back, the coloured one on
void break_ending_ball(EndingView& view, const EndingActor& actor, int colour) {
    const Vec3 turn = {static_cast<float>(actor.ball_turn[0]), static_cast<float>(actor.ball_turn[1]),
                       static_cast<float>(actor.ball_turn[2])};
    const Mtx m = piece_turn(turn);
    const float speed = 0.2f * (1.0f + 0.2f * piece_rand(view));
    for (int half = 0; half < 2; ++half) {
        EndingPiece& piece = view.pieces[static_cast<std::size_t>(view.next_piece++ % view.pieces.size())];
        piece = {};
        piece.used = true;
        piece.colour = half == 0 ? -1 : colour;
        piece.pos = piece.last = actor.pos + Vec3{0, 0.1f, 0};
        piece.turn = piece.last_turn = turn;
        piece.axis = {0, 0, half == 0 ? -1.0f : 1.0f};
        piece.vel = transform_vector(m, piece.axis) * speed + actor.vel;
    }
}

void clear_ending_pieces(EndingView& view) {
    for (EndingPiece& piece : view.pieces) {
        piece.used = false;
    }
}

// decomp: effect_ending_ballfrag_main: it slides off its open side, slows and falls
void step_ending_pieces(EndingView& view) {
    for (EndingPiece& piece : view.pieces) {
        if (!piece.used) {
            continue;
        }
        piece.last = piece.pos;
        piece.last_turn = piece.turn;
        const Mtx m = piece_turn(piece.turn);
        Vec3 vel = inverse_vector(m, piece.vel);
        const float along = dot(piece.axis, vel);
        vel = vel + piece.axis * (along * (along < 0 ? -0.3f : -0.05f));
        vel = vel * 0.99f;
        piece.vel = transform_vector(m, vel);
        piece.vel.y += -0.004899996f;
        piece.pos = piece.pos + piece.vel;
        piece.turn = {0.96f * piece.turn.x + 6144.0f * piece.vel.y, 0.96f * piece.turn.y + 6144.0f * piece.vel.z,
                      0.96f * piece.turn.z + 6144.0f * piece.vel.x};
        if (piece.pos.y < -200) {
            piece.used = false;
        }
    }
}

// decomp: ballfrag_draw_func
void draw_ending_pieces(const EndingView& view, const BallModels& balls, float alpha, Scene& scene) {
    for (const EndingPiece& piece : view.pieces) {
        if (!piece.used || balls.first < 0) {
            continue;
        }
        ModelDraw draw;
        draw.transform = translation(piece.last + (piece.pos - piece.last) * alpha);
        draw.transform = multiply(draw.transform, piece_turn(piece.last_turn + (piece.turn - piece.last_turn) * alpha));
        draw.sort = Sort::all;
        if (piece.colour < 0) {
            draw.model = balls.first + balls.clear_outside[0];
            scene.models.push_back(draw);
            draw.depth_write = false;
            draw.model = balls.first + balls.clear_inside[0];
            scene.models.push_back(draw);
            continue;
        }
        const BallColour& colour = balls.colours[piece.colour % ball_colours];
        draw.model = balls.first + colour.outside[0];
        scene.models.push_back(draw);
        draw.depth_write = false;
        draw.model = balls.first + colour.edge[0];
        scene.models.push_back(draw);
        draw.model = balls.first + colour.inside[0];
        scene.models.push_back(draw);
    }
}

// decomp: struct Blah, aiaiJointShadows .. gongonJointShadows: a joint, its shadow's colour, a nudge
// along the joint and the shadow's size
struct JointShadow {
    int joint;
    std::uint8_t r, g, b;
    float nudge_z;
    float size;
};
static constexpr int shadow_joints = 14;
static constexpr int shadow_order[shadow_joints] = {0, 7, 12, 22, 27, 21, 26, 15, 10, 24, 19, 8, 13, 5};
static constexpr float shadow_sizes[4][shadow_joints] = {
    {0.32f, 0.16f, 0.16f, 0.128f, 0.128f, 0.16f, 0.16f, 0.16f, 0.16f, 0.08f, 0.08f, 0.08f, 0.08f, 0.288f},
    {0.32f, 0.16f, 0.16f, 0.128f, 0.128f, 0.16f, 0.16f, 0.16f, 0.16f, 0.08f, 0.08f, 0.08f, 0.08f, 1.44f},
    {0.32f, 0.16f, 0.16f, 0.128f, 0.128f, 0.16f, 0.16f, 0.128f, 0.128f, 0.096f, 0.096f, 0.096f, 0.096f, 0.24f},
    {0.48f, 0.24f, 0.24f, 0.192f, 0.192f, 0.24f, 0.24f, 0.256f, 0.256f, 0.128f, 0.128f, 0.128f, 0.128f, 0.496f}};
// the body's colour, the limbs', each monkey's
static constexpr std::uint8_t shadow_colours[4][3][3] = {
    {{35, 37, 38}, {35, 37, 38}, {23, 24, 25}},
    {{24, 25, 25}, {32, 34, 35}, {23, 24, 25}},
    {{32, 27, 25}, {22, 24, 25}, {23, 24, 25}},
    {{33, 37, 38}, {37, 40, 41}, {25, 26, 28}}};
static constexpr float shadow_head_nudge[4] = {0.1f, 0.04f, 0.2f, 0.2f};

// decomp: ending_chara_draw's joint shadows (chara->unk36 & 1): a dark blob under each joint, along
// the light, smaller and lighter the higher it is
void draw_ending_shadows(const EndingView& view, const World& last, const World& world, ModelId shadow, Vec3 light,
                         const Mtx& camera, Vec3 eye, float alpha, Scene& scene) {
    if (shadow < 0 || light.y >= 0) {
        return;
    }
    for (int i = 0; i < 4; ++i) {
        const EndingActor& actor = world.ending.actors[i];
        const MonkeyView& monkey = view.monkeys[static_cast<std::size_t>(i)];
        if (actor.monkey > 3 || !monkey.used || (actor.flags & ending_actor_shadows) == 0 ||
            (actor.flags & ending_actor_hidden)) {
            continue;
        }
        const Vec3 pos = last.ending.actors[i].pos + (actor.pos - last.ending.actors[i].pos) * alpha;
        const Vec3 moved = pos - actor.pos;
        const float ground = pos.y - 0.4f;
        for (int k = 0; k < shadow_joints; ++k) {
            const int joint = shadow_order[k];
            const float nudge = k == shadow_joints - 1 ? shadow_head_nudge[actor.monkey] : 0.0f;
            Vec3 p = transform_point(ending_joint(view, actor, i, joint), {0, 0, nudge}) + moved;
            const float height = p.y - ground;
            if (height > 0.6f) {
                continue;
            }
            const float t = -(height / light.y);
            p = {p.x + light.x * t, ground, p.z + light.z * t};
            const float z = transform_point(camera, p).z;
            if (z >= -0.01f) {
                continue;
            }
            const float up = 1.6666666f * height;
            const int part = k == 0 ? 0 : (k <= 2 || k >= 9) ? 1 : 2;
            const std::uint8_t* c = shadow_colours[actor.monkey][part];
            const float shade = 0.003921569f * (1.0f - up);
            // a little toward the camera, as the original pulls it in front of the ground
            const float in = (0.005f + z) / z;
            p = eye + (p - eye) * in;
            const float size = (shadow_sizes[actor.monkey][k] + 0.2f * up) * in;
            ModelDraw draw;
            draw.model = shadow;
            draw.transform = translation(p);
            scale(draw.transform, {size, size, size});
            rotate_x(draw.transform, 0x4000);
            draw.colour = {c[0] * shade, c[1] * shade, c[2] * shade, 1};
            draw.depth_write = false;
            draw.sort = Sort::all;
            scene.models.push_back(draw);
        }
    }
}

// decomp: rend_efc_ape_face: over the picture, the monkey's face from close beside it. The original
// draws it over the finished screen and lays the screen back over what is far, `face` opaque: the
// face shows through at 1 - face
bool draw_ending_face(const EndingView& view, const Monkeys& monkeys, const World& last, const World& world,
                      float alpha, const Scene& under, Scene& out) {
    const Ending& ending = world.ending;
    const float face = last.ending.face + (ending.face - last.ending.face) * alpha;
    const EndingActor& actor = ending.actors[0];
    const MonkeyView& monkey = view.monkeys[0];
    if ((ending.flags & ending_flag_face) == 0 || face <= 0 || face >= 1 || actor.monkey > 3 || !monkey.used) {
        return false;
    }
    const Vec3 pos = last.ending.actors[0].pos + (actor.pos - last.ending.actors[0].pos) * alpha;
    const Mtx head = ending_joint(view, actor, 0, 5);
    const Vec3 moved = pos - actor.pos;
    const Vec3 look = transform_point(head, {0, 0, 0.1f}) + moved;
    const Vec3 eye = transform_point(head, {ending.face_side, 0, 0.2f}) + moved;
    const Vec3 d = look - eye;
    std::copy(std::begin(under.rect), std::end(under.rect), out.rect);
    out.camera = identity();
    rotate_x(out.camera, -arc_tangent(d.y, square_root(d.x * d.x + d.z * d.z)));
    rotate_y(out.camera, -(arc_tangent(d.x, d.z) - 0x8000));
    translate(out.camera, -eye);
    out.fov_y = under.fov_y;
    out.near_z = 0.01f;
    out.clear = false;
    out.ambient = under.ambient;
    out.lights = under.lights;
    MonkeyLook seen;
    seen.ball_pos = pos;
    seen.shirt = actor.monkey == (world.players[world.leader].monkey & 3) ? world.players[world.leader].ball_colour & 3 : 0;
    seen.tick = world.tick;
    seen.opacity = 1 - face;
    draw_monkey(monkeys.models, monkeys.motions, monkey, seen, alpha, out);
    return true;
}
