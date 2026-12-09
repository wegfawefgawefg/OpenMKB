// The boxing gloves on a course stage, drawn as Monkey Fight's.
#include "view/fight_view.hpp"

#include "world/glove.hpp"

static Vec3 between(Vec3 a, Vec3 b, float part) {
    return a + (b - a) * part;
}

void draw_course_gloves(const FightView& view, const World& last, const World& world, float part, Scene& scene) {
    for (int i = 0; i < max_players; ++i) {
        const int at = glove_ball(world, i);
        if (!has_glove(world, i) || at < 0 || world.players[i].phase == PlayerPhase::waiting) {
            continue;
        }
        const Ball& ball = world.balls[at];
        const Ball& before = last.balls[at];
        const Vec3 pos = before.used && before.player == i ? between(before.pos, ball.pos, part) : ball.pos;
        const bool fresh = !has_glove(last, i) || glove_ball(last, i) != at;
        draw_glove_on(view, world.gloves[i], fresh ? world.gloves[i] : last.gloves[i], pos, world.players[i].ball_colour,
                      part, scene);
    }
}
