// Rush and Race: a player who'd like the next stage nudges the leader from the pause menu. It pops
// up in a corner of every screen with their badge and name and a plea, wiggles, and fades.
#include "party.hpp"
#include "screens/player_badge.hpp"
#include "screens/rush_hud.hpp"
#include "screens/ui.hpp"
#include "state.hpp"
#include "world/course.hpp"

#include <algorithm>
#include <cmath>

static constexpr int nudge_steps = 60 * 4; // on screen
static constexpr int fade_steps = 30;      // the last of them
static constexpr int pop_steps = 12;

// what they say, in turns
static constexpr const char* pleas[] = {
    "next pls!!", "next stage!!", "skip it!!",  "i'm done",       "NEXT!!",    "mercy",
    "can we go??", "onward!!",    "bored now",  "this one's cursed", "move it!!", "go go go!!",
};
static constexpr int plea_count = static_cast<int>(std::size(pleas));

void step_nudges_shown(RushHud& hud, const World& world, Audio* audio) {
    for (NudgeShown& nudge : hud.nudges) {
        if (nudge.player >= 0 && ++nudge.steps >= nudge_steps) {
            nudge = {};
        }
    }
    for (int i = 0; i < world.cue_count; ++i) {
        const Cue& cue = world.cues[i];
        if (cue.kind != CueKind::rush_nudge || cue.player >= max_players) {
            continue;
        }
        // the newest first; the oldest goes when there's no room
        std::rotate(hud.nudges.rbegin(), hud.nudges.rbegin() + 1, hud.nudges.rend());
        hud.nudges[0] = {cue.player, cue.value % plea_count, 0};
        if (audio) {
            audio_play(*audio, sound_pause_cursor);
        }
    }
}

// in, past full size, and back
static float pop(float steps) {
    const float t = std::min(steps / pop_steps, 1.0f);
    return t < 0.6f ? t / 0.6f * 1.15f : 1.15f - 0.15f * (t - 0.6f) / 0.4f;
}

void draw_nudges(const State& state, Canvas& canvas, const RushHud& hud) {
    const World& world = state.seen;
    static constexpr float name_scale = 0.45f, plea_scale = 0.6f, right = 628;
    // FINAL FLOOR has the corner
    float bottom = is_final_floor(world.run) ? 420.0f : 470.0f;
    const float zoom = canvas.zoom;
    canvas.anchor = 1;
    // the stack grows as one about the screen's corner, however far up and left it reaches
    canvas.group_x = 640;
    canvas.group_y = 480;
    for (const NudgeShown& nudge : hud.nudges) {
        if (nudge.player < 0 || !world.players[nudge.player].here) {
            continue;
        }
        const Player& who = world.players[nudge.player];
        const std::string name = player_name(state, nudge.player);
        const std::string plea = pleas[nudge.words];
        const float badge = badge_width(BadgeFamily::big) * 0.8f;
        const float width = std::max(badge + 6 + std::min(text_width(Font::text, name) * name_scale, 170.0f),
                                     text_width(Font::text, plea) * plea_scale) + 24;
        static constexpr float height = 50;
        // drawn between steps
        const float steps = static_cast<float>(nudge.steps) + canvas.part;
        const float alpha = std::clamp((nudge_steps - steps) / fade_steps, 0.0f, 1.0f);
        // a shake from side to side that dies away
        const float shake = 5 * std::sin(steps * 0.9f) * std::exp(-steps / 22);
        const float left = right - width + shake, top = bottom - height;
        canvas.zoom = zoom * pop(steps);
        draw_wood(canvas, left, top, width, height, alpha * 0.95f);
        draw_player_badge(canvas, BadgeFamily::big, nudge.player, who.ball_colour,
                          {.x = left + 12, .y = top + 15, .align = Align::left_centre, .scale_x = 0.8f,
                           .scale_y = 0.8f, .colour = {1, 1, 1, alpha}});
        draw_words_fit(canvas, name, left + 18 + badge, top + 15, Align::left_centre, {1, 1, 1, alpha}, name_scale,
                       170);
        draw_words(canvas, plea, left + width / 2, top + 35, Align::centre, {1, 0.9f, 0.3f, alpha}, plea_scale);
        bottom = top - 4;
    }
    canvas.zoom = zoom;
    canvas.anchor = 0;
    canvas.group_x = canvas.group_y = -1;
}
