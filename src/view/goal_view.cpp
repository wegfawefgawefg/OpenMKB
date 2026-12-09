#include "view/goal_view.hpp"

#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/step.hpp"

#include <algorithm>

static constexpr float strip_length = 0.225f;
static constexpr float half_tape = 0.125f;
static constexpr Vec3 hook = {0, 2.8f, 0}; // the party ball's, in the goal's space
static constexpr float party_ball_radius = 0.75f;
static constexpr int mend_steps = 90; // with others still to come, a torn tape is mended
static constexpr int shut_steps = 120;

void add_tape_strips(ModelSet& naomi, const std::string& tape, int out[tape_cuts - 1],
                     float& tape_height) {
    const auto found = std::find_if(naomi.models.begin(), naomi.models.end(),
                                    [&](const Model& model) { return model.name == tape; });
    if (found == naomi.models.end() || found->shapes.empty()) {
        std::fill_n(out, tape_cuts - 1, -1);
        return;
    }
    tape_height = found->centre.y;
    const ModelShape shape = found->shapes[0];
    for (int i = 0; i < tape_cuts - 1; ++i) {
        Model strip;
        strip.name = tape + "_STRIP";
        strip.radius = 2;
        strip.bone_count = 2;
        for (int corner = 0; corner < 4; ++corner) {
            const bool top = corner % 2 == 0;
            ModelVertex vertex = {};
            vertex.position = {0, top ? half_tape : -half_tape, 0};
            vertex.normal = {0, 0, -1};
            std::fill_n(vertex.colour, 4, std::uint8_t{255});
            vertex.uv[0][0] = 1 - static_cast<float>(i + corner / 2) / (tape_cuts - 1);
            vertex.uv[0][1] = top ? 0.0f : 1.0f;
            vertex.bones[0] = static_cast<std::uint8_t>(corner / 2);
            vertex.weights[0] = 1;
            strip.vertices.push_back(vertex);
        }
        strip.indices = {0, 1, 2, 2, 1, 3};
        ModelShape& drawn = strip.shapes.emplace_back(shape);
        drawn.first_index = 0;
        drawn.index_count = 6;
        drawn.cull = Cull::none;
        out[i] = static_cast<int>(naomi.models.size());
        naomi.models.push_back(strip);
    }
}

// stretched across the goal. decomp: stobj_goaltape_init, goal_tape_reset
static void hang_tape(GoalView& view, float y) {
    for (int i = 0; i < tape_cuts; ++i) {
        const float across = static_cast<float>(tape_cuts - 1 - i) / (tape_cuts - 1);
        view.cuts[i].pos = {1.75f * across - 0.875f, y, 0};
        view.cuts[i].normal = {0, 0, 1};
        view.cuts[i].vel = {0, 0, 0};
    }
    std::fill_n(view.joined, tape_cuts - 1, true);
    view.held_y = y;
    view.torn_steps = 0;
}

void start_goals(std::vector<GoalView>& goals, const GoalModels& models, const World& world,
                 const Stage& stage) {
    goals.clear();
    for (std::size_t i = 0; i < stage.groups.size(); ++i) {
        for (const StageGoal& goal : stage.groups[i].goals) {
            GoalView& view = goals.emplace_back();
            view = {};
            hang_tape(view, models.tape_height);
            const Mtx space = multiply(world.groups[i].transform, placed(goal.pos, goal.rot));
            const Vec3 middle = transform_point(space, {0, models.tape_height, 0});
            const FloorHit floor = find_floor(world, stage, middle);
            view.floor_y = floor.hit ? inverse_point(space, floor.pos).y + 0.002f : 0.002f;
            view.hang = {0, -1, 0.1f};
            normalize(view.hang);
        }
    }
}

// as far from its neighbor as the tape is long. decomp: stobj_goaltape_main
static void pull_cut(TapeCut& cut, const TapeCut& neighbor) {
    Vec3 to = neighbor.pos - cut.pos;
    const float apart = normalize(to);
    if (apart > strip_length) {
        cut.vel = cut.vel + to * (1.05f * (apart - strip_length));
    } else {
        cut.pos = neighbor.pos - to * strip_length;
        cut.vel = cut.vel - to * dot(cut.vel, to);
    }
}

// decomp: stobj_goaltape_coli
static void push_cut(TapeCut& cut, Vec3 ball) {
    Vec3 to = cut.pos - ball;
    if (dot(to, to) > ball_radius * ball_radius) {
        return;
    }
    const Vec3 pushed = ball + with_length(to, ball_radius);
    cut.vel = cut.vel + (pushed - cut.pos);
    cut.pos = pushed;
    normalize(to);
    if (dot(to, cut.normal) < 0) {
        to = -to;
    }
    cut.normal = cut.normal + (to - cut.normal) * 0.125f;
    normalize(cut.normal);
}

// `down` and `carried`, the group's movement this step the other way, are in the goal's space.
// decomp: stobj_goaltape_main
static void step_tape(GoalView& view, const GoalModels& models, Vec3 down, Vec3 carried) {
    for (int i = 1; i < tape_cuts - 1; ++i) {
        TapeCut& cut = view.cuts[i];
        Vec3 bend = {0, 0, 0};
        for (const int side : {-1, 1}) {
            if (view.joined[side < 0 ? i - 1 : i]) {
                bend = bend + view.cuts[i + side].normal;
                pull_cut(cut, view.cuts[i + side]);
            }
        }
        cut.vel = cut.vel + down * 0.004f;
        Mtx turn = identity();
        rotate_y(turn, to_int(49152 * (cut.vel.x + cut.vel.z)));
        rotate_x(turn, to_int(98304 * cut.vel.y));
        cut.normal = transform_vector(turn, cut.normal);
        cut.normal = cut.normal + (bend - cut.normal) * 0.075f;
        normalize(cut.normal);
    }
    view.held_y = std::min(view.held_y + 1 / 60.0f, models.tape_height);
    view.cuts[0].pos.y = view.cuts[tape_cuts - 1].pos.y = view.held_y;
    for (int i = 1; i < tape_cuts - 1; ++i) {
        TapeCut& cut = view.cuts[i];
        if (view.joined[i - 1] && view.joined[i]) {
            cut.vel = cut.vel * 0.85f;
        } else {
            cut.vel = cut.vel + (carried - cut.vel) * 0.15f;
        }
        cut.pos = cut.pos + cut.vel;
        if (cut.pos.y < view.floor_y) {
            cut.pos.y = view.floor_y;
            cut.vel.y = 0;
            cut.normal = cut.normal * 0.9f + Vec3{0, 0.1f, 0};
            normalize(cut.normal);
        }
    }
}

// at the join nearest the ball. decomp: break_goaltape
static void tear_tape(GoalView& view, Vec3 ball, Vec3 vel) {
    if (view.torn_steps > 0) {
        return;
    }
    view.torn_steps = 1;
    int nearest = 0;
    for (int i = 1; i < tape_cuts - 1; ++i) {
        if (distance(view.cuts[i].pos, ball) < distance(view.cuts[nearest].pos, ball)) {
            nearest = i;
        }
    }
    view.joined[nearest] = false;
    view.cuts[nearest].vel = view.cuts[nearest].vel + vel;
    view.cuts[nearest + 1].vel = view.cuts[nearest + 1].vel + vel;
}

static Vec3 party_ball_hook(const StageGoal& goal) {
    return transform_point(placed(goal.pos, goal.rot), hook);
}

// decomp: stobj_goalbag_main
static void swing_party_ball(GoalView& view, const StageGoal& goal, Vec3 down, Vec3 carried) {
    view.swing = view.swing + down * 0.008f;
    view.swing = view.swing + (carried - view.swing) * 0.02f;

    // off the bar it hangs from
    const Mtx space = placed(goal.pos, goal.rot);
    const Vec3 bar = transform_point(space, {0, 3.55f, 0});
    const Vec3 side = transform_vector(space, {1, 0, 0});
    const Vec3 at = party_ball_hook(goal);
    const Vec3 end = at + view.hang * party_ball_radius;
    const float along = dot(end - bar, side);
    const Vec3 near = bar + side * along;
    Vec3 out = end - near;
    if (dot(out, out) < party_ball_radius * party_ball_radius) {
        normalize(out);
        view.hang = near + out * party_ball_radius - at;
        normalize(view.hang);
        const float into = dot(out, view.swing);
        if (into < 0) {
            view.swing = view.swing + out * (-1.5f * into);
        }
    }
    view.swing = view.swing - view.hang * dot(view.hang, view.swing);
    view.hang = view.hang + view.swing;
    normalize(view.hang);
    view.middle = at + view.hang * party_ball_radius;

    // open, with a bounce; then shut
    if (view.open_steps == 0) {
        return;
    }
    view.open_steps += 1;
    view.open_speed += view.open_steps > shut_steps ? -0.005f : 0.005f;
    view.open_speed *= 0.99f;
    view.open += view.open_speed;
    if (view.open > 1 || view.open < 0) {
        view.open = std::clamp(view.open, 0.0f, 1.0f);
        view.open_speed *= -0.5f;
    }
}

// the whole of the goal is knocked about by a ball
static void touch_goal(GoalView& view, const StageGoal& goal, const GroupPose& pose,
                       const Ball& ball, bool scored) {
    const Vec3 pos = inverse_point(pose.transform, ball.pos);
    const Vec3 vel = inverse_vector(pose.transform, ball.vel);
    const Mtx space = placed(goal.pos, goal.rot);
    const Vec3 in_goal = inverse_point(space, pos);
    for (int i = 1; i < tape_cuts - 1; ++i) {
        push_cut(view.cuts[i], in_goal);
    }
    const Vec3 middle = party_ball_hook(goal) + view.hang * party_ball_radius;
    if (distance(middle, pos) < party_ball_radius + ball_radius) {
        Vec3 away = middle - pos;
        normalize(away);
        const float into = dot(vel - view.swing, away);
        if (into > 0) {
            view.swing = view.swing + away * into;
        }
    }
    if (scored) {
        tear_tape(view, in_goal, inverse_vector(space, vel));
        if (view.open_steps == 0) {
            view.open_steps = 1;
            view.open_speed = 0.1f;
            view.swing = view.swing + vel * 0.5f;
        }
    }
}

static bool anyone_playing(const World& world) {
    for (const Ball& ball : world.balls) {
        if (ball.used && ball.state != BallState::goal) {
            return true;
        }
    }
    return false;
}

void step_goal_views(std::vector<GoalView>& goals, const GoalModels& models, const World& world,
                     const Stage& stage) {
    const Vec3 down = shared_down(world);
    const bool more_to_come = anyone_playing(world);
    std::size_t index = 0;
    for (std::size_t i = 0; i < stage.groups.size(); ++i) {
        const GroupPose& pose = world.groups[i];
        for (const StageGoal& goal : stage.groups[i].goals) {
            if (index >= goals.size()) {
                return;
            }
            GoalView& view = goals[index];
            const Vec3 in_group = inverse_vector(pose.transform, down);
            const Vec3 moved = transform_point(pose.prev_transform, goal.pos) -
                               transform_point(pose.transform, goal.pos);
            const Vec3 carried = inverse_vector(pose.transform, moved);
            const Mtx space = placed(goal.pos, goal.rot);

            // a while after a ball it is ready for the next
            if (view.torn_steps > 0 && ++view.torn_steps > mend_steps && more_to_come) {
                hang_tape(view, models.tape_height);
                view.held_y = -0.25f;
            }
            if (view.open_steps == shut_steps && !more_to_come) {
                view.open_steps -= 1; // stays open
            } else if (view.open_steps > shut_steps + 60 && view.open < 0.02f) {
                view.open_steps = 0;
                view.open = view.open_speed = 0;
            }

            step_tape(view, models, inverse_vector(space, in_group),
                      inverse_vector(space, carried));
            swing_party_ball(view, goal, in_group, carried);
            for (const Ball& ball : world.balls) {
                if (ball.used && ball.state >= BallState::play) {
                    const bool scored = ball.state == BallState::goal && ball.state_steps == 0 &&
                                        ball.goal == index && world.end != StageEnd::perfect;
                    touch_goal(view, goal, pose, ball, scored);
                }
            }
            index += 1;
        }
    }
}

static void add(Scene& scene, ModelId model, const Mtx& transform, Sort sort) {
    if (model >= 0) {
        ModelDraw& draw = scene.models.emplace_back();
        draw.model = model;
        draw.transform = transform;
        draw.sort = sort;
    }
}

// decomp: stobj_goaltape_draw, deform_goaltape_model
static void draw_tape(const GoalView& view, const GoalModels& models, const Mtx& space,
                      Scene& scene) {
    const int first_bone = static_cast<int>(scene.bones.size());
    for (const TapeCut& cut : view.cuts) {
        const Vec3 n = cut.normal;
        Mtx m = translation(cut.pos);
        rotate_y(m, arc_tangent(n.x, n.z) - 0x8000);
        rotate_x(m, arc_tangent(n.y, square_root(n.x * n.x + n.z * n.z)));
        scene.bones.push_back(m);
    }
    for (int i = 0; i < tape_cuts - 1; ++i) {
        if (view.joined[i] && models.strips[i] >= 0) {
            add(scene, models.strips[i], space, Sort::none);
            scene.models.back().first_bone = first_bone + i;
        }
    }
}

static void draw_digits(const GoalModels& models, const Mtx& space, int clock, Scene& scene) {
    int time = std::clamp(clock, 0, 1000 * 60) * 100 / 60; // 5 digits
    for (int i = 0; i < 5; ++i) {
        const bool small = i < 2;
        Mtx m = space;
        translate(m, {small ? -0.45f * static_cast<float>(i) : -0.6666f * static_cast<float>(i - 2),
                      0, 0});
        add(scene, (small ? models.small_digits : models.large_digits)[time % 10], m,
            Sort::translucent);
        time /= 10;
    }
}

// decomp: stobj_goalbag_draw
static void draw_party_ball(const GoalView& view, const GoalModels& models, const StageGoal& goal,
                            const Mtx& place, Scene& scene) {
    Mtx unturned = identity();
    rotate_y(unturned, -goal.rot.y);
    const Vec3 hang = transform_vector(unturned, view.hang);
    Mtx m = multiply(place, translation(party_ball_hook(goal)));
    rotate_y(m, goal.rot.y);
    rotate_x(m, arc_tangent(hang.z, hang.y) - 0x8000);
    rotate_z(m, arc_tangent(hang.x, square_root(hang.z * hang.z + hang.y * hang.y)));
    if (view.open == 0) {
        add(scene, models.party_ball, m, Sort::translucent);
        return;
    }
    translate(m, {0, -0.5f * view.open, 0});
    const int turn = static_cast<int>(9102 * view.open);
    Mtx half = m;
    rotate_z(half, -turn);
    add(scene, models.party_ball_halves[0], half, Sort::translucent);
    half = m;
    rotate_z(half, turn);
    add(scene, models.party_ball_halves[1], half, Sort::translucent);
}

void draw_goal(const GoalView& view, const GoalModels& models, const StageGoal& goal,
               const Mtx& place, int clock, Scene& scene) {
    const Mtx space = multiply(place, placed(goal.pos, goal.rot));
    draw_tape(view, models, space, scene);
    draw_digits(models, space, clock, scene);
    draw_party_ball(view, models, goal, place, scene);
}
