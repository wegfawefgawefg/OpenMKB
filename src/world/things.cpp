// Bananas, bumpers and jamabars.
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/course.hpp"
#include "world/step.hpp"

#include <algorithm>

static constexpr float jamabar_travel = 2.5f;

static int count_bananas(const World& world, const Stage& stage) {
    int left = 0;
    int index = 0;
    for (const AnimGroup& group : stage.groups) {
        for (std::size_t i = 0; i < group.bananas.size(); ++i) {
            left += !banana_taken(world, index++);
        }
    }
    return left;
}

// decomp: ev_world_main
Vec3 shared_down(const World& world) {
    Vec3 down = {0, 0, 0};
    for (const Player& player : world.players) {
        if (plays(player)) {
            Mtx tilt = identity();
            rotate_x(tilt, player.tilt_x);
            rotate_z(tilt, player.tilt_z);
            down = down + inverse_vector(tilt, {0, -1, 0});
        }
    }
    normalize(down);
    return down;
}

// decomp: stobj_jamabar_main
static void slide_jamabar(Jamabar& bar, const StageObject& object, const GroupPose& pose,
                          Vec3 down) {
    const Mtx space = multiply(pose.transform, placed(object.pos, object.rot));
    const float pull = static_cast<float>(inverse_vector(space, down).z * 0.016);
    bar.speed += pull;
    bar.speed = static_cast<float>(bar.speed * 0.97);
    bar.offset += bar.speed;
    if (bar.offset < -jamabar_travel) {
        bar.offset = -jamabar_travel;
        bar.speed = bar.speed < 0 ? -bar.speed : bar.speed;
    } else if (bar.offset > 0) {
        bar.offset = 0;
        bar.speed = bar.speed > 0 ? -bar.speed : bar.speed;
    }
    bar.prev_at = bar.at;
    bar.at = bar.offset;
}

// where a moving ball first touches something round that stands still. decomp:
// test_moving_spheres_hit_pos
static void stop_at_sphere(BallBody& body, Vec3 centre, float radius) {
    const Vec3 from = body.prev_pos - centre;
    const Vec3 moved = (body.pos - centre) - from;
    const float squares = dot(moved, moved);
    if (squares == 0) {
        return;
    }
    const float apart = body.radius + radius;
    const float along = dot(from, moved);
    const float outside = dot(from, from) - apart * apart;
    const float inside_root = along * along - squares * outside;
    if (0 > inside_root) {
        return;
    }
    if (0 >= outside) {
        body.pos = body.prev_pos;
        return;
    }
    if (!(0 >= squares + along + along + outside) && (0 <= along || -along >= squares)) {
        return;
    }
    const float part = -(along + square_root(inside_root)) / squares;
    body.pos = body.prev_pos + (body.pos - body.prev_pos) * part;
}

// decomp: stobj_bumper_coli
static bool collide_bumper(BallBody& body, const ModelSphere& model, const StageObject& bumper) {
    const Vec3 centre = transform_point(placed(bumper.pos, bumper.rot), model.centre);
    const float radius = 0.75f * model.radius;
    if (!moving_spheres_touch(body.prev_pos, body.pos, centre, centre, body.radius, radius)) {
        return false;
    }
    stop_at_sphere(body, centre, model.radius);
    Vec3 away = body.pos - centre;
    normalize(away);
    // off it, and a push besides
    const float back = static_cast<float>(-1.5 * dot(away, body.vel));
    if (back > 0) {
        body.vel = body.vel + away * back;
    }
    body.vel = {static_cast<float>(body.vel.x + 0.05 * away.x),
                static_cast<float>(body.vel.y + 0.05 * away.y),
                static_cast<float>(body.vel.z + 0.05 * away.z)};
    body.pos = centre + away * static_cast<float>(radius + body.radius + 0.01);
    return true;
}

// the ball against a side's edge; `x`, `y` is how far out past it the ball is, in the side's space
static void collide_edge(BallBody& body, const Mtx& side, Vec3 edge, float x, float y, float z) {
    const float squares = x != 0 ? sum_of_squares(x, z) : sum_of_squares(y, z);
    if (squares > body.radius * body.radius) {
        return;
    }
    Vec3 normal = {x == 0 ? 0.0f : x < 0 ? -1.0f : 1.0f, y == 0 ? 0.0f : y < 0 ? -1.0f : 1.0f, 0};
    if (squares > tiny) {
        normal = Vec3{x, y, z} * inverse_root(squares);
    }
    collide_plane(body, transform_point(side, edge), transform_vector(side, normal));
}

// an upright side of a jamabar. decomp: collide_ball_with_rect
static void collide_side(BallBody& body, Vec3 middle, Vec3 normal, float width) {
    if (dot(body.prev_pos - middle, normal) < 0 || dot(body.pos - middle, normal) > body.radius) {
        return;
    }
    Mtx side = translation(middle);
    rotate_y(side, arc_tangent(normal.x, normal.z));
    const Vec3 pos = inverse_point(side, body.pos);
    const float half_width = width * 0.5f;
    const float half_height = 0.5f;
    if (pos.x < -half_width - body.radius || pos.x > half_width + body.radius ||
        pos.y < -half_height - body.radius || pos.y > half_height + body.radius) {
        return;
    }
    if (pos.x < -half_width) {
        collide_edge(body, side, {-half_width, 0, 0}, pos.x + half_width, 0, pos.z);
    } else if (pos.x > half_width) {
        collide_edge(body, side, {half_width, 0, 0}, pos.x - half_width, 0, pos.z);
    } else if (pos.y < -half_height) {
        collide_edge(body, side, {0, -half_height, 0}, 0, pos.y + half_height, pos.z);
    } else if (pos.y > half_height) {
        collide_edge(body, side, {0, half_height, 0}, 0, pos.y - half_height, pos.z);
    } else {
        collide_plane(body, middle, normal);
    }
}

// decomp: stobj_jamabar_coli, collide_ball_with_jamabar
static bool collide_jamabar(BallBody& body, const ModelSphere& model, const StageObject& object,
                            Jamabar& bar) {
    Mtx rest = placed(object.pos, object.rot);
    const Vec3 at = transform_point(rest, {0, 0, bar.at});
    const Vec3 was = transform_point(rest, {0, 0, bar.prev_at});
    const Vec3 to_centre = transform_vector(rest, model.centre);
    if (!moving_spheres_touch(body.prev_pos, body.pos, was + to_centre, at + to_centre, body.radius,
                              model.radius)) {
        return false;
    }
    // turned x, y, z, where everything else is z, y, x
    Mtx space = translation(at);
    rotate_x(space, object.rot.x);
    rotate_y(space, object.rot.y);
    rotate_z(space, object.rot.z);
    body.pos = inverse_point(space, body.pos);
    body.prev_pos = inverse_point(space, body.prev_pos);
    body.vel = inverse_vector(space, body.vel);

    const float z = body.pos.z;
    collide_side(body, {0, 0.5f, 1.75f}, {0, 0, 1}, 1);
    collide_side(body, {-0.5f, 0.5f, 0}, {-1, 0, 0}, 3.5f);
    collide_side(body, {0, 0.5f, -1.75f}, {0, 0, -1}, 1);
    collide_side(body, {0.5f, 0.5f, 0}, {1, 0, 0}, 3.5f);

    // the push goes most of the way into the bar
    const float push = static_cast<float>(0.75 * (body.pos.z - z));
    bar.offset -= push;
    body.pos.z += push;
    const float speed = bar.speed;
    if (push * speed > 0) {
        bar.speed = static_cast<float>(bar.speed * 0.5);
        body.vel.z = static_cast<float>(body.vel.z + 2.5 * (speed - bar.speed));
    }
    body.pos = transform_point(space, body.pos);
    body.prev_pos = transform_point(space, body.prev_pos);
    body.vel = transform_vector(space, body.vel);
    return true;
}

// decomp: give_bananas, item_coin_collect
static void take_banana(World& world, const StageBanana& banana, int player, Vec3 pos) {
    PlayerScore& score = world.scores[player];
    score.score = std::min(score.score + (banana.bunch ? 1000 : 100), 999999999);
    score.bananas = static_cast<std::uint16_t>(score.bananas + (banana.bunch ? 10 : 1));
    // the 1UP: there are no lives, so it is score
    if (score.bananas >= 100 && counts_falls(world)) {
        score.bananas -= 100;
        score.score = std::min(score.score + one_up_score, 999999999);
        add_cue(world, CueKind::extra_life, player, 0, pos);
    }
    score.bananas = std::min<std::uint16_t>(score.bananas, 999);
    add_cue(world, CueKind::banana, player, banana.bunch, pos);
}

static void collide_bananas(World& world, const Stage& stage, const Ball& ball, BallBody& body) {
    int index = 0;
    for (int i = 0; i < static_cast<int>(stage.groups.size()); ++i) {
        for (const StageBanana& banana : stage.groups[i].bananas) {
            const int number = index++;
            if (banana_taken(world, number)) {
                continue;
            }
            if (body.group != i) {
                move_to_group(world, body, i);
            }
            if (moving_spheres_touch(body.prev_pos, body.pos, banana.pos, banana.pos, body.radius,
                                     banana.bunch ? 0.75f : 0.5f)) {
                world.bananas_taken[number / 32] |= 1u << number % 32;
                take_banana(world, banana, ball.player,
                            transform_point(world.groups[i].transform, banana.pos));
            }
        }
    }
}

// decomp: do_object_collision
bool collide_stage_things(World& world, const Stage& stage, Ball& ball) {
    BallBody body = make_body(ball);
    bool hit = false;
    bool bumped = false;
    int index = 0;
    for (int i = 0; i < static_cast<int>(stage.groups.size()); ++i) {
        for (const StageObject& bumper : stage.groups[i].bumpers) {
            if (body.group != i) {
                move_to_group(world, body, i);
            }
            if (collide_bumper(body, stage.bumper, bumper)) {
                hit = true;
                bumped = true;
                add_cue(world, CueKind::bumper, ball.player, index,
                        transform_point(world.groups[i].transform, bumper.pos));
            }
            index += 1;
        }
    }
    int bar = 0;
    for (int i = 0; i < static_cast<int>(stage.groups.size()); ++i) {
        for (const StageObject& jamabar : stage.groups[i].jamabars) {
            if (bar == max_jamabars) {
                break;
            }
            if (body.group != i) {
                move_to_group(world, body, i);
            }
            hit |= collide_jamabar(body, stage.jamabar, jamabar, world.jamabars[bar++]);
        }
    }
    collide_bananas(world, stage, ball, body);
    if (hit) {
        if (body.group != 0) {
            move_to_group(world, body, 0);
        }
        ball.pos = body.pos;
        ball.vel = body.vel;
    }
    return bumped;
}

// decomp: ev_stobj_main, ev_obj_collision_main
void step_things(World& world, const Stage& stage) {
    const Vec3 down = shared_down(world);
    int bar = 0;
    for (std::size_t i = 0; i < stage.groups.size(); ++i) {
        for (const StageObject& jamabar : stage.groups[i].jamabars) {
            if (bar < max_jamabars) {
                slide_jamabar(world.jamabars[bar++], jamabar, world.groups[i], down);
            }
        }
    }
    for (Ball& ball : world.balls) {
        if (ball.used && (ball.state == BallState::play || ball.state == BallState::goal)) {
            collide_stage_things(world, stage, ball);
        }
    }
    world.bananas_left = static_cast<std::uint16_t>(count_bananas(world, stage));
}
