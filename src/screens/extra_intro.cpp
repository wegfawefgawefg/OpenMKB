// Game 1 before Extra or Master (world/extra_intro.cpp): the monkey's two speeches in a text box and
// EXTRA STAGE in huge faint letters scrolling by, and the screen fading in and out.
// decomp: submode_game_extra_wait_func, hud_show_extra_stage_scroller, extra_stage_scroller_sprite_main
#include "screens/extra_intro.hpp"
#include "screens/speech_box.hpp"
#include "screens/text.hpp"
#include "screens/ui.hpp"
#include "world/course2.hpp"
#include "world/step.hpp"

#include <algorithm>
#include <array>
#include <cmath>

// by monkey: AiAi, MeeMee, Baby, GonGon. decomp: extraIntroSpeech, expertExIntroSpeech, masterIntroSpeech
using Speech = std::array<std::string, 4>;
static const Speech extra_speeches[4] = {
    {"z9/a/Congratulations! You didn't miss anything!", "a/You get to play the extra stages!",
     "a/They're all very difficult,", "a/but try your best!"},
    {"z9/a/I can't believe you didn't miss anything!", "z8/a/But, you still have to clear the extra stages!",
     "a/Make sure to try your hardest", "a/on these stages, too!"},
    {"a/Goo goo! You didn't miss anyting!", "a/You can pway da extra stages!", "a/It's a wittle bit hard,",
     "a/but do your best!"},
    {"z9/a/You passed everything without missing!!!", "a/Now, onto the extra stages!",
     "a/It's time for a real challenge!", "a/You must rule over all the stages!"},
};
static const Speech expert_speeches[4] = {
    {"z8/a/You cleared all the stages without continuing!", "a/You can play the extra stages now!",
     "a/They're all very difficult,", "a/but try your best!"},
    {"z7/a/You cleared everything without having to continue!",
     "z7/a/But, there's still extra stages that you have to clear!", "a/Make sure to try your hardest",
     "a/on these stages, too!"},
    {"z9/a/You passed eberyting without continuing!", "a/You can pway da extra stages now!",
     "a/It's a wittle bit hard,", "a/but do your best!"},
    {"z7/a/Congratulations! You cleared everything without continuing!", "a/Onto the extra stages!",
     "a/You must rule over all the stages!", "a/Go go go!!!"},
};
static const Speech master_speeches[4] = {
    {"z8/a/Congratulations! You cleared the extra stages!", "z8/a/Now you can try to clear the master stages!",
     "a/If you can pass these,", "a/you will be the best player ever!"},
    {"z7/a/Wow... I can't believe you passed the extra stages!", "a/You really are something!",
     "a/But, there's still more!", "z7/a/Now try to clear the master stages! Good luck!"},
    {"z7/a/You cleared da extra stages, too??? You are gweat!", "z8/a/But, now you have to pway da master stages!",
     "a/Dese ones are bery hard,", "a/but do your best!"},
    {"a/You cleared the extra stages!!!!", "a/Congraaaaaatulations! Good job!", "a/Now, onto your final challenge!",
     "a/The master stages!"},
};

// game 2's, one line each: before Extra and Master Extra, then before Master. decomp2: noContinueText,
// tryExtraText, extraClearText, tryMasterText
using Speech2 = std::array<std::string, 2>;
static const Speech2 extra_speeches2[4] = {
    {"You finished without using a continue!", "Now you can try the Extra level!"},
    {"You finished without using a continue!", "Now you can challenge the Extra level!"},
    {"You compweted without a continue!", "Now go to da Extra level!"},
    {"I finished without using a continue!", "Now it's time to complete the Extra level!"},
};
static const Speech2 master_speeches2[4] = {
    {"Congratulations! You completed the Extra level!", "Now try the Master level!"},
    {"I want you to challenge ... ", "the Master level."},
    {"I am so happy that I completed the Extra level!", "I'm gonna challenge the Master level!"},
    {"I completed the Extra level!", "I'm sure I can complete the Master level!"},
};

// decomp: extraStageScrollLines: y, size, see-through, speed
struct ScrollLine {
    float y, size, alpha, speed;
};
static constexpr ScrollLine scroll_lines[5] = {
    {200, 6, 0.05f, 6}, {450, 15, 0.04f, 4}, {50, 3, 0.06f, 10}, {450, 9, 0.04f, 8}, {50, 6, 0.05f, 6},
};
static constexpr int scroll_every = 120;

// where the box is at `at` of the intro (a step and a part): the first speech from 60, the second
// from 300 as the first goes, all gone from 540
struct SpeechMoment {
    SpeechPhase phase = SpeechPhase::none;
    float steps = 0;
    int first = 0;   // the speech's first line: 0 or 2
    int typing = -1; // steps of typing, -1 for all of it
};

static SpeechMoment speech_moment(float at) {
    const auto typing = [](float steps) { return static_cast<int>(steps) + 1; };
    if (at < 60) {
        return {};
    }
    if (at < 90) {
        return {SpeechPhase::opening, at - 60, 0, 0};
    }
    if (at < 300) {
        return {SpeechPhase::shown, at - 90, 0, typing(at - 90)};
    }
    if (at < 330) {
        return {SpeechPhase::closing, at - 300, 0, -1};
    }
    if (at < 360) {
        return {SpeechPhase::opening, at - 330, 2, 0};
    }
    if (at < 540) {
        return {SpeechPhase::shown, at - 360, 2, typing(at - 360)};
    }
    if (at < 570) {
        return {SpeechPhase::closing, at - 540, 2, -1};
    }
    return {};
}

// the skip came after step `before` (-1: never): the box closes from wherever it was then
static SpeechMoment speech_at(float at, int before) {
    if (before < 0 || at < static_cast<float>(extra_intro_skip_to)) {
        return speech_moment(at);
    }
    SpeechMoment moment = speech_moment(static_cast<float>(before));
    if (moment.phase == SpeechPhase::none) {
        return moment;
    }
    const float closing = at - static_cast<float>(extra_intro_skip_to);
    if (moment.phase == SpeechPhase::closing) {
        moment.steps += closing; // the swap's closing carries on
    } else {
        moment.typing = moment.phase == SpeechPhase::opening ? 0 : moment.typing;
        moment.phase = SpeechPhase::closing;
        moment.steps = closing;
    }
    if (moment.steps >= 30) {
        moment.phase = SpeechPhase::none;
    }
    return moment;
}

static void draw_extra_intro2(Canvas& canvas, const ExtraIntroSeen& seen, float real, float at, int before);

void draw_extra_intro(Canvas& canvas, const ExtraIntroSeen& seen, float alpha) {
    // the step taken last and the part of the next, in real steps and on the intro's clock
    const float real = static_cast<float>(seen.steps - 1) + alpha;
    const int before = seen.skip > 0 ? seen.skip - 1 : -1;
    const float at = seen.skip > 0 ? static_cast<float>(extra_intro_skip_to) + real - static_cast<float>(seen.skip)
                                   : real;
    if (seen.two) {
        draw_extra_intro2(canvas, seen, real, at, before);
        return;
    }

    // the faint lines, made every 120 steps till the skip, gone with the stage
    const float ui_zoom = canvas.zoom;
    canvas.zoom = 1;
    for (int i = 0; i < 5; ++i) {
        const int made = i * scroll_every;
        if (real < static_cast<float>(made) || (before >= 0 && made > before)) {
            continue;
        }
        const ScrollLine& line = scroll_lines[i];
        Look look;
        look.x = 640 - line.speed * (real - static_cast<float>(made) + 1);
        look.y = line.y;
        look.align = Align::left_centre;
        look.scale_x = line.size;
        look.scale_y = 0.75f * line.size;
        look.colour = {1, 1, 1, line.alpha};
        draw_text(canvas, Font::asc_32x32, seen.speech == 2 ? "MASTER STAGE" : "EXTRA STAGE", look);
    }
    canvas.zoom = ui_zoom;

    // the monkey's words
    const SpeechMoment moment = speech_at(at, before);
    if (moment.phase == SpeechPhase::none) {
        return;
    }
    const Speech* speeches = seen.speech == 2 ? master_speeches : seen.speech == 1 ? expert_speeches : extra_speeches;
    const Speech& speech = speeches[seen.monkey & 3];
    SpeechBox box;
    box.lines = std::span<const std::string>(speech.data() + moment.first, 2);
    box.phase = moment.phase;
    box.steps = moment.steps;
    box.typed = moment.typing < 0 ? -1 : speech_typed(box.lines, moment.typing);
    draw_speech_box(canvas, box);
}

// GO TO THE on the top bar, EXTRA STAGE on the bottom one: each letter slides 60 out from the middle,
// unseen, then flashes on a sine, in the screen fade. decomp2: create_go_to_extra_or_master_stages_sprites,
// g_sprite_go_to_the_disp
static void draw_go_to_the(Canvas& canvas, const std::string& text, float y, bool bottom, float counter,
                           float scale_x, float fade) {
    const float width = text_width(Font::asc2_72x64, text) * scale_x;
    float pen = 320 - 0.5f * width + 0.5f * 72 * scale_x;
    canvas.group_x = 320; // the line grows about its middle as one
    canvas.group_y = y;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const std::string letter(1, text[i]);
        const float along = counter * 2 - static_cast<float>(i) * 16;
        const float slid = std::clamp(along, 0.0f, 60.0f);
        const float advance = text_width(Font::asc2_72x64, letter) * scale_x;
        if (slid <= 0) {
            pen += advance;
            continue;
        }
        float alpha = 0.01f;
        if (slid >= 60) {
            const float flash = std::sin(static_cast<float>(static_cast<std::int16_t>(static_cast<int>(std::max(along, 0.0f)) << 9)) *
                                         (6.28318531f / 65536));
            alpha = std::max(flash, 0.01f);
        }
        Look look;
        look.x = pen;
        look.y = y + (bottom ? slid : -slid);
        look.align = Align::centre;
        look.scale_x = scale_x;
        look.colour = {1, 1, 1, alpha * fade};
        look.add = bottom ? Colour{1, 1, 0, 0} : Colour{0, 1, 1, 0};
        draw_text(canvas, Font::asc2_72x64, letter, look);
        pen += advance;
    }
    canvas.group_x = canvas.group_y = -1;
}

static void draw_extra_intro2(Canvas& canvas, const ExtraIntroSeen& seen, float real, float at, int before) {
    // the screen fade's: in over the first 120, out over the last 60
    const float in = std::clamp(at / 120, 0.0f, 1.0f);
    const float out = std::clamp((at - static_cast<float>(extra_intro_skip_to)) / 60, 0.0f, 1.0f);
    const float shown = at >= static_cast<float>(extra_intro_skip_to) ? 1 - out : in;
    const float mask = at >= static_cast<float>(extra_intro_skip_to) ? out : in < 1 ? 1 - in : 0;
    const float ui_zoom = canvas.zoom;
    canvas.zoom = 1;
    draw_fill(canvas, -640, 0, 1920, 480, {0, 0, 0, 0.5f + 0.5f * mask});
    draw_fill(canvas, -640, 0, 1920, 64, {0, 0, 0, 1});
    draw_fill(canvas, -640, 416, 1920, 64, {0, 0, 0, 1});
    const char* kind = seen.speech == static_cast<int>(ExtraSpeech::master_extra) ? "MASTER EXTRA STAGE"
                       : seen.speech == static_cast<int>(ExtraSpeech::master) ? "MASTER STAGE"
                                                                              : "EXTRA STAGE";
    draw_go_to_the(canvas, "GO TO THE", 100, false, real - 119, 0.6f, shown);
    draw_go_to_the(canvas, kind, 392, true, real - 179,
                   seen.speech == static_cast<int>(ExtraSpeech::master_extra) ? 0.5f : 0.6f, shown);
    canvas.zoom = ui_zoom;

    const SpeechMoment moment = speech_at(at, before);
    if (moment.phase == SpeechPhase::none) {
        return;
    }
    const Speech2* speeches = seen.speech == static_cast<int>(ExtraSpeech::master) ? master_speeches2 : extra_speeches2;
    const Speech2& speech = speeches[seen.monkey & 3];
    SpeechBox box;
    box.rows = 1;
    box.two = true;
    box.lines = std::span<const std::string>(speech.data() + moment.first / 2, 1);
    box.phase = moment.phase;
    box.steps = moment.steps;
    box.typed = moment.typing < 0 ? -1 : speech_typed(box.lines, moment.typing, 1);
    draw_speech_box(canvas, box);
}

void follow_extra_intro(ScreenFade& fade, const World& before, const World& seen) {
    const bool was = before.screen == Screen::stage && before.end == StageEnd::extra_intro;
    const bool is = seen.screen == Screen::stage && seen.end == StageEnd::extra_intro;
    const Colour black = {0, 0, 0, 1};
    // a course's last goal replay: 60 before its end, black over 61 and the song out over 60 (the A that cuts
    // a replay short isn't taken there). decomp: submode_game_goal_replay_main_func; decomp2:
    // smd_game_goal_replay_tick, Story's too where a world's scene follows
    const int fade_at = seen.replay_steps - 60;
    const bool replay = seen.screen == Screen::stage && seen.end == StageEnd::goal_replay;
    const bool scene_next = story_stage_ends_world(seen);
    if (replay && (last_floor(seen) || scene_next) && seen.end_steps == fade_at && fade_at > 0 &&
        !(before.end == StageEnd::goal_replay && before.end_steps == fade_at)) {
        start_screen_fade(fade, FadeKind::out, black, 61, true);
    }
    // Story's other goals: 15 before the replay's end (where the leader's A takes it), white over 16, the
    // board's song coming in (stage_sounds.cpp); the board comes in from it over 30. decomp2:
    // smd_game_goal_replay_tick, dmd_scen_return_init
    const int left = seen.replay_steps - seen.end_steps;
    const bool was_replay = before.screen == Screen::stage && before.end == StageEnd::goal_replay;
    if (replay && seen.run.course == Course::story && !scene_next && left <= story_return_steps && left >= 0 &&
        !(was_replay && before.replay_steps - before.end_steps <= story_return_steps)) {
        start_screen_fade(fade, FadeKind::out, {1, 1, 1, 1}, story_return_steps + 1);
    }
    // what follows comes in from that black: game 1's ending with its song at once (its own 30 from black is
    // ending_screen.cpp's; submode_game_ending_init_func), the results over 60 with theirs rising alongside
    // (result_init's u_play_music(60, 3)), the staff roll over 30 (credits_init, ours when Cutscenes are off).
    // The Extra intro's own is below
    // (`before` is the replay's world up to the cut back, so the first steps of what follows are looked for)
    const bool held = fade.kind == FadeKind::hold && seen.screen == Screen::stage && seen.end_steps <= 2;
    const bool ending = held && seen.end == StageEnd::ending && seen.game == Game::one;
    const bool after_replay = held && (seen.end == StageEnd::results || seen.end == StageEnd::staff_roll);
    if (ending) {
        fade.kind = FadeKind::none;
        fade.timer = 0;
        fade.music = false;
    } else if (after_replay) {
        const bool results = seen.end == StageEnd::results;
        fade.music = results && fade.music;
        start_screen_fade(fade, FadeKind::in, black, results ? 60 : 30);
    }
    // the results' A: white over 60 with the music. decomp: submode_game_result_menu_func
    if (seen.screen == Screen::stage && seen.end == StageEnd::results && seen.end_skip != 0 &&
        !(before.end == StageEnd::results && before.end_skip != 0)) {
        start_screen_fade(fade, FadeKind::out, {1, 1, 1, 1}, 60, true);
    }
    if (is && (!was || seen.end_steps == 0)) {
        // decomp: start_screen_fade(FADE_IN|FADE_ABOVE_SPRITES, 0, 120), the song rising with it (u_play_music(120, 3))
        fade.colour = black;
        fade.kind = FadeKind::hold;
        start_screen_fade(fade, FadeKind::in, black, 120, true);
    }
    if (is && extra_intro_at(seen) > extra_intro_skip_to && (!was || extra_intro_at(before) <= extra_intro_skip_to)) {
        start_screen_fade(fade, FadeKind::out, black, 60, true);
    }
    if (was && !is && seen.screen == Screen::stage) {
        // decomp: start_screen_fade(FADE_IN, 0, 30) on Extra's first floor; its song starts at once, the intro's
        // having stopped
        fade.music = false;
        start_screen_fade(fade, FadeKind::in, black, 30);
    }
}
