// Monkey Dogfight's results: the screen darkens and a card per plane slides in from the right with
// its number, its rocking face, the ball's face and the score counting up. decomp2: dogfight_hud.c
// dogfight_show_results, dogfight_results_fade_main, dogfight_draw_results_panel. The original has
// four cards in two rows; ours go on in rows of two for up to eight.
#include "screens/dogfight_hud.hpp"

#include "screens/target_hud.hpp"
#include "screens/text.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

static constexpr float fps = 60;

// decomp2: dogfight_show_results, dogfight_results_fade_main: counted up from 1.5 s, over half a
// second plus half the score's square root in steps, at most 2 s
static int shown_score(int score, float steps) {
    const float counting = steps - 1.5f * fps;
    if (counting <= 0 || score <= 0) {
        return 0;
    }
    const float frames = std::min(0.5f * fps + 0.5f * std::sqrt(static_cast<float>(score)), 2 * fps);
    const int step = std::max(static_cast<int>(static_cast<float>(score) / frames), 1);
    return std::min(score, step * static_cast<int>(counting));
}

// The results phase starts as the original's panel is made, a second into dogfight_round_over:
// its timer is the phase's steps and a second
float dogfight_winners_at(const World& world) {
    return world.dogfight_rules.survival ? 0 : 5 * fps;
}

// decomp2: dogfight_pick_winners: the top score, or in Survival everyone still flying
int dogfight_round(const World& world, int player) {
    const Dogfight& fight = world.dogfight;
    const bool survival = world.dogfight_rules.survival != 0;
    int best = -1, winners = 0;
    for (int i = 0; i < max_players; ++i) {
        if (fight.pilots[i].in) {
            best = std::max(best, fight.pilots[i].score);
        }
    }
    const auto won = [&](int i) {
        const Pilot& pilot = fight.pilots[i];
        return pilot.in && (survival ? !pilot.out : pilot.score == best);
    };
    for (int i = 0; i < max_players; ++i) {
        winners += won(i);
    }
    if (!won(player)) {
        return 0;
    }
    return winners > 1 ? 2 : 1;
}

void draw_dogfight_results(Canvas& canvas, const World& world, float steps) {
    if (world.dogfight_rules.survival) {
        return; // no panel: the winners at once
    }
    static constexpr DogBitmap numbers[4] = {dog2_result_red, dog2_result_blue, dog2_result_yellow,
                                             dog2_result_green};
    // the dark screen: in over half a second to half, out over another from 4 s
    const float dark = steps < 4 * fps ? std::min(0.5f, steps / fps) : std::max(0.0f, 0.5f - (steps - 4 * fps) / fps);
    draw_bitmap(canvas, bmp_com_white_mask8x8, {.x = 320, .y = 240, .align = Align::centre, .scale_x = 200,
                                               .scale_y = 100, .colour = {0, 0, 0, dark}});
    // the panel: in from the right over half a second, out to the left over another from 4 s
    // (decomp2: dogfight_results_panel_main)
    if (steps > 5 * fps) {
        return;
    }
    const float slide = std::max(0.0f, 640 - steps * (640 / (0.5f * fps))) -
                        std::max(0.0f, steps - 4 * fps) * (640 / (0.5f * fps));
    std::array<int, max_players> order{};
    int count = 0;
    for (int i = 0; i < max_players; ++i) {
        if (world.dogfight.pilots[i].in && world.balls[i].used) {
            order[static_cast<std::size_t>(count++)] = i;
        }
    }
    const int rows = (count + 1) / 2;
    const float top = count <= 2 ? 188 : 240 - 52 * static_cast<float>(rows);
    const float gap = 104;
    const int t = static_cast<int>(steps);
    const float rock = 2048 * std::sin(static_cast<float>(t * 0x190 + 0x4000) * (3.14159265f / 32768));
    float smile = 2 * static_cast<float>(t % 60) / 60;
    smile = smile > 1 ? 2 - smile : smile;
    const Colour brown = rgb(0x5C, 0x3B, 0x1B, 0); // added to the picture's colour, not its alpha
    for (int k = 0; k < count; ++k) {
        const int i = order[static_cast<std::size_t>(k)];
        const float x = 80 + slide + (k % 2 == 1 ? 240.0f : 0.0f);
        const float y = top + gap * static_cast<float>(k / 2);
        draw_bitmap(canvas, dog2(numbers[i & 3]), {.x = x, .y = y});
        draw_bitmap(canvas, dog2(dog2_result_frame), {.x = 104 + x, .y = y});
        const int monkey = world.players[i].monkey;
        const float turn = rock * (360.0f / 65536);
        draw_bitmap(canvas, monkey_face(monkey, false),
                    {.x = 58 + x, .y = 42 + y, .align = Align::centre, .scale_x = 0.5f, .scale_y = 0.325f, .turn = turn});
        draw_bitmap(canvas, monkey_face(monkey, true),
                    {.x = 58 + x, .y = 42 + y, .align = Align::centre, .scale_x = 0.5f, .scale_y = 0.325f, .turn = turn,
                     .colour = {1, 1, 1, smile}});
        draw_dogfight_face(canvas, world, i, 44 + x, 66 + y, 0.2f, 0.25f, 1);
        draw_bitmap(canvas, dog2(dog2_score_word), {.x = 103 + x, .y = 25 + y, .colour = {0, 0, 0, 1}, .add = brown});
        char text[16];
        std::snprintf(text, sizeof(text), "%6d", shown_score(std::min(world.dogfight.pilots[i].score, 999999), steps));
        draw_text(canvas, Font::dog_main_score, text, {.x = 114 + x, .y = 47 + y, .colour = {0, 0, 0, 1}, .add = brown});
    }
}
