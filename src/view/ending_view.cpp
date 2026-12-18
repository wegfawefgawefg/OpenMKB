// Game 1's ending as it is seen: its monkeys posed at the world's frames, the camera following the
// world's aims, the bananas, sparkles and flashes. decomp: ending.c ending_chara_draw,
// ending_banana_main/_draw, set_*_ending_bananas; ending_camera.c ending_camera_place/_move
#include "view/ending_view.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/ending_data.hpp"
#include "view/stage_view.hpp"

#include <algorithm>
#include <cmath>

static bool shown(const World& world) {
    return world.screen == Screen::stage && world.started_game == Game::one && world.started_stage == ending_stage &&
           (world.end == StageEnd::ending || world.end == StageEnd::results);
}

bool ending_shown(const World& world) {
    return shown(world);
}

static float randf(EndingView& view) {
    view.seed = view.seed * 0x41C64E6Du + 0x3039u;
    return static_cast<float>((view.seed >> 16) & 0x7FFF) / 32767.0f;
}

static int randi(EndingView& view) {
    return static_cast<int>(randf(view) * 32767.0f);
}

// the monkey's own place, as draw_monkey puts it
static Mtx actor_place(const MonkeyView& monkey) {
    const Mtx facing = to_mtx(monkey.facing);
    return multiply(translation(transform_vector(facing, {0, -0.12f, 0})), facing);
}

Mtx ending_joint(const EndingView& view, const EndingActor& actor, int i, int joint) {
    const MonkeyView& monkey = view.monkeys[static_cast<std::size_t>(i)];
    const Mtx m = multiply(translation(actor.pos), actor_place(monkey));
    return multiply(m, monkey.bones[static_cast<std::size_t>(joint % body_bones)]);
}

static Vec3 joint_point(const EndingView& view, const EndingActor& actor, int i, int joint, Vec3 at) {
    return transform_point(ending_joint(view, actor, i, joint), at);
}

// decomp: the ape thread's placing, mot_ape's posing at the world's frame
static void pose_actors(EndingView& view, const MotionSet& set, const EndingMotions& motions, const Ending& ending) {
    for (int i = 0; i < 4; ++i) {
        const EndingActor& actor = ending.actors[i];
        MonkeyView& monkey = view.monkeys[static_cast<std::size_t>(i)];
        if (actor.monkey > 3 || actor.playing < 0) {
            monkey.used = false;
            continue;
        }
        const EndingMotion& motion = motions.monkeys[actor.monkey][static_cast<std::size_t>(actor.playing)];
        const bool fresh = !monkey.used || monkey.monkey != static_cast<Monkey>(actor.monkey);
        if (fresh) {
            monkey.index = actor.playing;
            monkey.blend_frames = 0;
        }
        monkey.used = true;
        monkey.monkey = static_cast<Monkey>(actor.monkey);
        Mtx turn = identity();
        rotate_z(turn, actor.turn[2]);
        rotate_y(turn, actor.turn[1] - 0x4000);
        rotate_x(turn, actor.turn[0]);
        monkey.last_facing = monkey.facing;
        monkey.facing = to_quat(turn);
        monkey.last_bones = monkey.bones;
        // a new motion blends in from the pose it left (decomp: ape_skel_anim_main)
        if (!fresh && monkey.index != actor.playing) {
            pose_to_parts(monkey.bones, monkey.frozen);
            monkey.blend = 0;
            monkey.blend_frames = motion.blend_frames;
        }
        monkey.index = actor.playing;
        if (motion.motion > 0) {
            pose_body(set, monkey.monkey, motion.motion, static_cast<float>(actor.frame) + actor.fraction, monkey.bones);
        }
        if (monkey.blend_frames > 0) {
            blend_pose(monkey.frozen, monkey.blend / monkey.blend_frames, monkey.bones);
            monkey.blend += 1;
            if (monkey.blend > monkey.blend_frames) {
                monkey.blend_frames = 0;
            }
        }
        // decomp: ape_face_dir at the camera (unk70 1) or a point (2)
        monkey.look_point = actor.looks == 2 ? actor.look : view.eye;
        monkey.has_look_point = actor.looks != 0;
        turn_monkey_head(monkey, actor.pos, actor.looks != 0);
        if (fresh) {
            monkey.last_bones = monkey.bones;
            monkey.last_facing = monkey.facing;
        }
    }
}

// where a glide is this step (EndingAim::glide)
static Vec3 glide_point(const EndingView& view, const Ending& ending) {
    const float steps = static_cast<float>(static_cast<std::uint16_t>(ending.steps - view.glide_at));
    const float t = std::min(steps / static_cast<float>(std::max<int>(ending.aim.glide_steps, 1)), 1.0f);
    return view.glide_from + (view.glide_to - view.glide_from) * t;
}

// a glide starting: from the camera or the aim, to a point only the view knows
static void start_glide(EndingView& view, const Ending& ending, int leader) {
    const EndingAim& aim = ending.aim;
    view.glide = aim.glide;
    view.glide_at = aim.glide_at;
    switch (aim.glide) {
    case ending_glide_look: // decomp: unk2C = cameraInfo.lookAt
        view.glide_from = view.look;
        view.glide_to = aim.look;
        break;
    case ending_glide_out: { // decomp: the end of ending_state_expert_gorcam_main, its unk4.y as the original has it
        const Vec3 from = view.eye;
        const Vec3 out = with_length({from.x, 0, from.z}, 8.0f);
        view.glide_from = from;
        view.glide_to = from + Vec3{out.x - from.y, 4.5f - from.y, out.z - from.y};
        break;
    }
    case ending_glide_face: { // decomp: ending_state_expert_apecam_main at 180, joint 5
        Vec3 to = joint_point(view, ending.actors[leader], leader, 5, {0, 0, 0.3f});
        to.y += -0.3f;
        to.z += 1.0f;
        view.glide_from = aim.eye;
        view.glide_to = to;
        break;
    }
    default:
        break;
    }
}

static Vec3 aim_eye(const EndingView& view, const Ending& ending) {
    const EndingAim& aim = ending.aim;
    if (aim.glide == ending_glide_out || aim.glide == ending_glide_face) {
        return glide_point(view, ending);
    }
    if (aim.eye_mode == 2) {
        return joint_point(view, ending.actors[aim.eye_actor], aim.eye_actor, aim.eye_joint, aim.eye_at);
    }
    return aim.eye_mode == 3 ? view.held_eye : aim.eye;
}

static Vec3 aim_look(const EndingView& view, const Ending& ending) {
    const EndingAim& aim = ending.aim;
    if (aim.look_mode == 2) {
        return joint_point(view, ending.actors[aim.look_actor], aim.look_actor, aim.look_joint, aim.look_at);
    }
    if (aim.glide == ending_glide_look) {
        return glide_point(view, ending);
    }
    return view.banana_look ? view.banana_at : aim.look;
}

// decomp: ending_camera_place, ending_camera_move
static void follow_aim(EndingView& view, const Ending& ending, int leader) {
    const EndingAim& aim = ending.aim;
    if (aim.glide != ending_glide_none && (aim.glide != view.glide || aim.glide_at != view.glide_at)) {
        start_glide(view, ending, leader);
    }
    view.last_eye = view.eye;
    view.last_look = view.look;
    // eye_mode 3: from where it is, drifting on (unk4 = camera eye, unk10 = its velocity, moved on by
    // ending_main after the scene's step and before the camera's)
    if (aim.eye_mode == 3 && !view.holding) {
        view.holding = true;
        view.held_eye = view.eye;
        view.held_vel = view.eye_vel;
    } else if (aim.eye_mode != 3) {
        view.holding = false;
    }
    if (view.holding) {
        view.held_vel = view.held_vel * (aim.drag ? 0.99f : 1.0f);
        view.held_eye = view.held_eye + view.held_vel;
    }
    const Vec3 eye_to = aim_eye(view, ending), look_to = aim_look(view, ending);
    if (!view.placed || aim.cuts != view.cuts) {
        view.placed = true;
        view.cuts = aim.cuts;
        view.eye = eye_to;
        view.look = look_to;
        // a held eye is unk4/unk10 there; a look at a joint zeroes the eye's velocity, not the look's
        // (the look's is camera_clear's 0)
        const Vec3 eye_vel = aim.eye_mode == 3 ? view.held_vel : aim.eye_vel;
        view.eye_vel = aim.eye_mode == 2 || aim.look_mode == 2 ? Vec3{0, 0, 0} : eye_vel;
        view.look_vel = aim.look_mode == 2 ? Vec3{0, 0, 0} : aim.look_vel;
        view.last_eye = view.eye;
        view.last_look = view.look;
    }
    const Vec3 eye_before = view.eye, look_before = view.look;
    // held with drag is unk0 1 there: eased to the drifting point, not on it
    if (aim.eye_mode == 0 || (aim.eye_mode == 3 && aim.drag == 0)) {
        view.eye = eye_to;
    } else {
        view.eye_vel = view.eye_vel + ((eye_to - view.eye) * 0.05f - view.eye_vel) * 0.5f;
        view.eye = view.eye + view.eye_vel;
    }
    if (aim.look_mode == 0) {
        view.look = look_to;
    } else {
        view.look_vel = view.look_vel + ((look_to - view.look) * 0.1f - view.look_vel) * 0.2f;
        view.look = view.look + view.look_vel;
    }
    view.eye_vel = view.eye - eye_before;
    view.look_vel = view.look - look_before;
}

static EndingBanana* free_banana(EndingView& view) {
    for (EndingBanana& banana : view.bananas) {
        if (banana.kind == 0) {
            banana = {};
            return &banana;
        }
    }
    return nullptr;
}

static void sparkle(Effects& effects, Vec3 pos, EndingView& view) {
    if (effects.list.size() >= max_effects) {
        return;
    }
    Effect& effect = effects.list.emplace_back();
    effect.kind = EffectKind::twinkle;
    effect.pos = effect.last = pos + Vec3{(randf(view) - 0.5f) * 0.6f, (randf(view) - 0.5f) * 0.6f, (randf(view) - 0.5f) * 0.6f};
    effect.vel = {0, -0.01f, 0};
    effect.steps = 30;
    effect.size = 0.6f;
    effect.end_size = 0.1f;
    effect.colour = {1, 1, 0.8f, 1};
}

// a turn as the original's s16 holds it: the same rotation, within one turn of 0
static float s16_turn(float turn) {
    return static_cast<float>(static_cast<std::int16_t>(static_cast<std::int32_t>(turn)));
}
static Vec3 s16_turn(Vec3 turn) {
    return {s16_turn(turn.x), s16_turn(turn.y), s16_turn(turn.z)};
}

// decomp: ending_banana_main's kinds 4-10
static void step_bananas(EndingView& view, Effects& effects, const World& world) {
    const Ending& ending = world.ending;
    Vec3 ahead = view.look - view.eye;
    normalize(ahead);
    for (EndingBanana& banana : view.bananas) {
        banana.last = banana.pos;
        banana.last_turn = banana.turn;
        switch (banana.kind) {
        case 4: { // falling all round the camera
            Mtx turn = identity();
            rotate_y(turn, randi(view) & 0x7FFF);
            rotate_x(turn, randi(view) & 0x7FFF);
            Vec3 at = transform_vector(turn, {0, 0, 30.0f * randf(view)});
            at.y += 60;
            const float along = dot(at, ahead);
            if (along < 0) {
                at = at - ahead * along;
                if (length(at) > 80) {
                    at = with_length(at, 80 * randf(view));
                }
            }
            banana.pos = banana.last = view.eye + at;
            banana.vel = {0.2f * (randf(view) - 0.5f), -0.2f * randf(view), 0.2f * (randf(view) - 0.5f)};
            banana.spin = Vec3{randf(view) - 0.5f, randf(view) - 0.5f, randf(view) - 0.5f} * 2048.0f;
            banana.turn = {randf(view) * 32767, randf(view) * 32767, randf(view) * 32767};
            banana.last_turn = banana.turn;
            banana.size = 0.3f * (1 + randf(view));
            banana.alpha = 0;
            banana.kind = 5;
            break;
        }
        case 5:
            banana.vel = banana.vel * 0.99f;
            banana.vel.y += -0.008f;
            banana.pos = banana.pos + banana.vel;
            banana.turn = banana.turn + banana.spin;
            banana.alpha += 0.1f * (1.1f - banana.alpha);
            if (banana.pos.y < view.eye.y - 60) {
                banana.kind = 4;
            }
            break;
        case 7: // riding down in front of the camera
            banana.spin = banana.spin * 0.99f;
            banana.turn = banana.turn + banana.spin;
            banana.vel.y += -0.008f;
            banana.height += banana.vel.y;
            if (banana.height <= 0) {
                banana.height = 0;
                banana.vel.y *= banana.vel.y < 0 ? -0.125f : 1.0f;
            }
            banana.pos = view.eye + Vec3{banana.side, banana.height + 3.2f * banana.size, banana.depth};
            banana.alpha += 0.1f * (1.1f - banana.alpha);
            break;
        case 9: { // the beginner's, floating down to its hand
            banana.timer = banana.timer > 0 ? banana.timer - 1 : 0;
            if (banana.timer < 60) {
                const float per = 1.0f / static_cast<float>(banana.timer + 1);
                banana.vel = (Vec3{0.15016f, 20.07f, -60.0f} - banana.pos) * per;
                banana.pos = banana.pos + banana.vel;
                if (banana.timer == 0) {
                    // to the model's own turn, the nearest way round (unk30 is an S16Vec there)
                    banana.spin = banana.spin * 0.92f - s16_turn(banana.turn) * 0.1f;
                }
            } else {
                banana.vel = {0.025f * (0.15016f - banana.pos.x), 0.025f * (20.07f - banana.pos.y), 0};
                banana.pos = banana.pos + banana.vel;
                sparkle(effects, banana.pos, view);
            }
            banana.turn = banana.turn + banana.spin;
            banana.alpha += 0.1f * (1.1f - banana.alpha);
            if (ending.banana == 2) {
                banana.kind = 10;
            }
            break;
        }
        case 10: { // in its hand
            const EndingActor& actor = ending.actors[0];
            banana.pos = actor.pos + Vec3{0.15016f, 0.07f, 0};
            banana.turn = {static_cast<float>(actor.turn[0]), static_cast<float>(actor.turn[1]), static_cast<float>(actor.turn[2])};
            // drawn between steps from where it was, the short way round, not back through the float's turns
            banana.last_turn = banana.turn + s16_turn(banana.last_turn - banana.turn);
            break;
        }
        default:
            break;
        }
    }
    // the camera keeps looking where the banana last floated (unk2C is left there)
    if (view.bananas[0].kind == 9) {
        view.banana_at = view.bananas[0].pos;
    }
    view.banana_look = (view.bananas[0].kind == 9 || view.bananas[0].kind == 10) && ending.aim.look_mode != 2;
}

static void spawn_bananas(EndingView& view, const World& world) {
    const Ending& ending = world.ending;
    const int state = static_cast<int>(ending.state);
    // decomp: spawn_beginner_banana at 414, it then floats 234 steps
    if (ending.banana == 1 && view.bananas[0].kind == 0) {
        EndingBanana& banana = view.bananas[0];
        banana = {};
        banana.kind = 9;
        banana.timer = 234;
        banana.size = 0.4f;
        banana.pos = banana.last = ending.aim.look;
        banana.turn = {randf(view) * 32767, randf(view) * 32767, randf(view) * 32767};
        banana.last_turn = banana.turn;
        banana.spin = {256.0f * (randf(view) - 0.5f), 16.0f * (randf(view) - 0.5f), 4096.0f * (0.5f + randf(view))};
    }
    // decomp: set_cam_ride_ending_bananas, at 270 after Advanced, at 300 in Expert's falling bananas
    if ((state == 12 && ending.timer == 270) || (state == 18 && ending.timer == 300)) {
        if (EndingBanana* banana = free_banana(view)) {
            const float steps = static_cast<float>(ending.timer - 30);
            banana->kind = 7;
            banana->size = 2.0f * (1 + 0.5f * randf(view));
            banana->turn = {randf(view) * 32767, randf(view) * 32767, randf(view) * 32767};
            banana->spin = Vec3{randf(view) - 0.5f, randf(view) - 0.5f, randf(view) - 0.5f} * 4096.0f;
            banana->vel = {0, -0.2f * randf(view), 0};
            banana->side = randf(view) - 0.5f;
            banana->depth = randf(view) - 0.5f;
            banana->height = -0.5f * (steps * (2.0f * banana->vel.y + -0.008f * steps));
            banana->pos = banana->last = view.eye;
        }
    }
    // decomp: set_freefall_ending_bananas, more and more as the end comes
    const bool advanced_rain = state == 12 && ending.timer < 300 && ending.timer > 0;
    const bool expert_rain = state == 18 && ending.timer < 420 && ending.timer > 0;
    if (advanced_rain || expert_rain) {
        const float t = 1.0f - static_cast<float>(ending.timer) * (advanced_rain ? 0.0033333334f : 0.0023809525f);
        if (randf(view) < t) {
            if (EndingBanana* banana = free_banana(view)) {
                banana->kind = 4;
                banana->model = view.next_model++ & 1;
            }
        }
    }
}

void step_ending_view(EndingView& view, Effects& effects, const MotionSet& set, const EndingMotions& motions,
                      const World& world, const Stage* stage, const StageView& stage_view) {
    if (!shown(world)) {
        view = {};
        return;
    }
    const Ending& ending = world.ending;
    if (ending.steps < view.steps) {
        view = {}; // gone back
    }
    view.steps = ending.steps;
    pose_actors(view, set, motions, ending);
    spawn_bananas(view, world);
    step_bananas(view, effects, world);
    follow_aim(view, ending, world.players[world.leader].monkey & 3);
    step_house_view(view, world, stage, stage_view);
    step_ending_pieces(view);
    for (int i = 0; i < 4; ++i) {
        const EndingActor& actor = ending.actors[i];
        if (actor.monkey > 3) {
            continue;
        }
        const bool rising = (actor.state == 7 && actor.timer > 0) || actor.state == 8 || actor.state == 10;
        if (rising && (actor.flags & ending_actor_hidden) == 0) {
            sparkle(effects, actor.pos, view);
        }
        // its ball breaking in two (ET_ENDING_BALLFRAG), gone when it has one again
        const int had = view.balls[static_cast<std::size_t>(i)];
        if (had >= 0 && actor.ball < 0) {
            break_ending_ball(view, actor, had);
        } else if (had < 0 && actor.ball >= 0) {
            clear_ending_pieces(view);
        }
        view.balls[static_cast<std::size_t>(i)] = actor.ball;
    }
}

bool ending_camera(const EndingView& view, float alpha, Mtx& camera) {
    if (!view.placed) {
        return false;
    }
    const Vec3 eye = view.last_eye + (view.eye - view.last_eye) * alpha;
    const Vec3 look = view.last_look + (view.look - view.last_look) * alpha;
    const Vec3 d = look - eye;
    const int yaw = arc_tangent(d.x, d.z) - 0x8000;
    const int pitch = arc_tangent(d.y, square_root(d.x * d.x + d.z * d.z));
    camera = identity();
    rotate_x(camera, -pitch);
    rotate_y(camera, -yaw);
    translate(camera, -eye);
    return true;
}

static Mtx turned(Vec3 pos, Vec3 turn, float size) {
    Mtx m = translation(pos);
    rotate_y(m, static_cast<int>(turn.y));
    rotate_x(m, static_cast<int>(turn.x));
    rotate_z(m, static_cast<int>(turn.z));
    scale(m, {size, size, size});
    return m;
}

void draw_ending_view(const EndingView& view, const Monkeys& monkeys, const StageView& stage, ModelId beginner_banana,
                      const World& last, const World& world, float alpha, Scene& scene) {
    if (!shown(world)) {
        return;
    }
    const Ending& ending = world.ending;
    for (int i = 0; i < 4; ++i) {
        const EndingActor& actor = ending.actors[i];
        const EndingActor& before = last.ending.actors[i];
        const MonkeyView& monkey = view.monkeys[static_cast<std::size_t>(i)];
        if (actor.monkey > 3 || !monkey.used) {
            continue;
        }
        const Vec3 pos = before.pos + (actor.pos - before.pos) * alpha;
        if ((actor.flags & ending_actor_hidden) == 0) {
            MonkeyLook look;
            look.ball_pos = pos;
            look.shirt = actor.monkey == (world.players[world.leader].monkey & 3) ? world.players[world.leader].ball_colour & 3 : 0;
            look.tick = world.tick;
            draw_monkey(monkeys.models, monkeys.motions, monkey, look, alpha, scene);
        }
        // decomp: ending_chara_draw_ball, the clear ball round it
        if (actor.ball >= 0) {
            BallLook ball;
            ball.place = translation(pos + Vec3{0, 0.1f, 0});
            rotate_y(ball.place, actor.ball_turn[1]);
            rotate_x(ball.place, actor.ball_turn[0]);
            rotate_z(ball.place, actor.ball_turn[2]);
            ball.colour = actor.ball;
            draw_ball(monkeys.balls, ball, scene);
        }
    }
    // the bananas: the stage's own banana models (HOUSE_BANANA, SEAL_BANANA), the beginner's common.nlobj's
    const PlaceModel house = find_model(stage, "HOUSE_BANANA"), seal = find_model(stage, "SEAL_BANANA");
    for (const EndingBanana& banana : view.bananas) {
        if (banana.kind == 0 || banana.kind == 4) {
            continue;
        }
        ModelDraw draw;
        if (banana.kind >= 9) {
            draw.model = beginner_banana;
        } else {
            draw.model = banana.model ? seal.id : house.id;
        }
        if (draw.model < 0) {
            continue;
        }
        const Vec3 pos = banana.last + (banana.pos - banana.last) * alpha;
        const Vec3 turn = banana.last_turn + (banana.turn - banana.last_turn) * alpha;
        draw.transform = turned(pos, turn, banana.size);
        draw.colour.a = std::clamp(banana.alpha, 0.0f, 1.0f);
        draw.sort = draw.colour.a < 1 ? Sort::all : Sort::none;
        scene.models.push_back(draw);
    }
    draw_ending_pieces(view, monkeys.balls, alpha, scene);
    Mtx camera;
    if (ending_camera(view, alpha, camera)) {
        draw_house_view(view, camera, stage, last, world, alpha, scene);
        const auto shadow = monkeys.common.find("polyshadow01");
        const Vec3 light = stage.lights.empty() ? Vec3{0, -1, 0} : stage.lights[0].direction;
        const Vec3 eye = view.last_eye + (view.eye - view.last_eye) * alpha;
        draw_ending_shadows(view, last, world, shadow != monkeys.common.end() ? shadow->second : -1, light, camera, eye,
                            alpha, scene);
    }
}
