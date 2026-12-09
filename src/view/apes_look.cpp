// Where game 2's apes in balls look: points are offered every step and each ape turns its head to the
// best it was offered (it keeps the last when none is). decomp2: ball.c set_ball_look_point and the
// ball's ape thread (check_ball_teeter, ape_face_dir), item_coin.c, adv.c
#include "view/apes.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "stage/stage.hpp"
#include "view/monkey.hpp"
#include "view/monkeys.hpp"
#include "world/collide.hpp"
#include "world/step.hpp"

// decomp2: set_ball_look_point. As the original: the worth is cut for each ball in turn, and the
// first ball that has a better point stops the rest being offered it
static void offer(BallApes& apes, const World& world, const Stage& stage, int skip, Vec3 point, float worth) {
    for (int i = 0; i < max_balls; ++i) {
        const Ball& ball = world.balls[static_cast<std::size_t>(i)];
        const Ape& ape = apes.apes[static_cast<std::size_t>(i)];
        float& best = apes.look_worths[static_cast<std::size_t>(i)];
        if (!ball.used || !ape.used || i == skip) {
            continue;
        }
        Vec3 way = point - ball.pos;
        const float away = normalize(way);
        if (away > tiny) {
            worth /= away;
        }
        if (best > worth) {
            break;
        }
        // the way it is going; on the floor, the floor's up (BALL_FLAG_00: -unk114)
        Vec3 going = ball.vel;
        if (ball.on_ground) {
            const FloorHit floor = find_floor(world, stage, ball.pos);
            going = floor.hit ? floor.normal : Vec3{0, 1, 0};
        } else {
            going.y = going.y == 0 ? tiny : going.y;
            normalize(going);
        }
        worth *= (dot(going, way) + 0.5f) * 0.75f;
        if (best > worth) {
            break;
        }
        // the way it faces: its -x a quarter turn about y, the ape facing -z
        Mtx quarter = identity();
        rotate_y(quarter, -0x4000);
        const Vec3 facing = transform_vector(quarter, transform_vector(to_mtx(ape.facing), {-1, 0, 0}));
        worth *= dot(facing, way) + 0.5f;
        if (best < worth) {
            best = worth;
            apes.look_points[static_cast<std::size_t>(i)] = point;
        }
    }
}

void offer_ape_looks(BallApes& apes, const World& world, const Stage& stage, const Monkeys& monkeys) {
    // each other ball (decomp2: ball_func's offer under ballModeFlags 4)
    for (int i = 0; i < max_balls; ++i) {
        const Ball& ball = world.balls[static_cast<std::size_t>(i)];
        if (ball.used && ball.state != BallState::waiting) {
            offer(apes, world, stage, i, ball.pos, 0.75f);
        }
    }
    // the bananas still there (decomp2: item_coin.c's item tick)
    int banana = 0;
    for (std::size_t g = 0; g < stage.groups.size(); ++g) {
        for (const StageBanana& found : stage.groups[g].bananas) {
            if (!banana_taken(world, banana++)) {
                offer(apes, world, stage, -1, transform_point(world.groups[g].transform, found.pos), 1.0f);
            }
        }
    }
    // the how-to's look at the map (decomp2: adv.c's point between 4140 and 3540)
    for (int i = 0; i < max_balls; ++i) {
        if (monkeys.demo_looks[static_cast<std::size_t>(i)] != 0) {
            offer(apes, world, stage, -1, monkeys.demo_look_points[static_cast<std::size_t>(i)], 1.0f);
        }
    }
    // an edge it teeters at, below the ball (decomp2: check_ball_teeter)
    for (int i = 0; i < max_balls; ++i) {
        const MonkeyView& view = monkeys.views[static_cast<std::size_t>(i)];
        const Ball& ball = world.balls[static_cast<std::size_t>(i)];
        if (!ball.used || !view.used || view.edge < 0 || view.edge > 3) {
            continue;
        }
        Vec3 points[4];
        monkey_edge_points(view, ball.pos, points);
        offer(apes, world, stage, -1, {points[view.edge].x, ball.pos.y - 1, points[view.edge].z}, 0.5f);
    }
}

// decomp2: the ball's ape thread: ape_face_dir at its look point, then lookPointPrio 0
void turn_ape_head(BallApes& apes, const ApeCharacter& files, int index) {
    const std::size_t i = static_cast<std::size_t>(index);
    Ape& ape = apes.apes[i];
    ape_face_dir(ape, files, apes.looks[i], apes.look_rests[i], to_mtx(ape.facing), ape.pos, apes.look_points[i]);
    apes.look_worths[i] = 0;
}
