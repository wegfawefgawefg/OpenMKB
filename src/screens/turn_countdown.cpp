// Monkey Bowling's own countdown digits, the ones on its aim and power, here for any turn that waits.
#include "screens/turn_countdown.hpp"

#include "screens/text.hpp"
#include "world/step.hpp"

#include <string>

float draw_turn_countdown(Canvas& canvas, const World& world, int player, float top) {
    const int left = idle_turn_countdown(world, player);
    if (left == 0) {
        return 0;
    }
    draw_text(canvas, Font::num_26x38, std::to_string(left), {.x = 320, .y = top, .align = Align::centre_top});
    return 38;
}
