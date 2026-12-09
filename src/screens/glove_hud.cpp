// The boxing glove's corner on a course stage: the glove and its button, bright when a punch is ready.
#include "screens/icons.hpp"
#include "screens/prompts.hpp"
#include "screens/stage_hud.hpp"
#include "screens/ui.hpp"
#include "world/glove.hpp"

void draw_glove_hud(Canvas& canvas, const World& world, int player, float alpha) {
    if (player < 0 || player >= max_players || !has_glove(world, player) || glove_ball(world, player) < 0) {
        return;
    }
    const Glove& glove = world.gloves[player];
    const float shown = (glove.state == GloveState::ready ? 1.0f : 0.45f) * alpha;
    draw_icon(canvas, Icon::glove, 604, 440, 34, 0, shown);
    draw_prompt_words(canvas, canvas.seat, "{accept}", 580, 440, Align::right_centre, {1, 1, 1, shown}, 1);
}
