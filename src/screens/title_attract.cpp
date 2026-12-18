// The attract loop: after 1200 steps on the title it fades to black, a built-in replay comes in with
// READY and GO (attract_replay.cpp), and once it's in the goal the three ranking tables come in turn
// over it and more replays, Beginner, Advanced, Expert, with the logo rolled off by the title bars
// (Start: the title's banner comes down over it for 30, then the title); then the opening demo (attract_demo.cpp), then the
// title; the AV logo scene (attract_logo.cpp) when the disc has no replays. decomp: adv.c submode_adv_title_main_func's timer, submode_adv_game_*,
// submode_adv_ranking_main_func, ranking_screen.c show_rank_title_logo, rnk_title_sprite_main.
#include "screens/title_attract.hpp"
#include "screens/banners.hpp"
#include "screens/fade.hpp"
#include "screens/speech_box.hpp"
#include "screens/text.hpp"
#include "view/cutscene.hpp"
#include "view/stage_things.hpp"

#include <algorithm>
#include <cstdio>

static constexpr int title_stands = 1200; // submode_adv_title_init's submodeTimer
static constexpr int ranking_steps = 2520;
// game 2's movie: its story's first chapter in three, scenes 1-9, 10-14 and 15-18 (from 0 here).
// decomp2: adv.c movieStages (12, 13, 14: author.c's AUTHOR_ADV0-2)
static constexpr int movie_chapter = 0;
static constexpr int movie_first[] = {0, 9, 14};
static constexpr int movie_last[] = {8, 13, 17};
static constexpr int movie_parts = 3;

void start_title_attract(TitleAttract& attract, AttractPart part_asked, ScreenFade& fade, GameData& data) {
    AttractPart part = part_asked;
    const TextureId splash2 = attract.splash2;
    ReplayShelf shelf = std::move(attract.shelf);
    ReplayShelf shelf2 = std::move(attract.shelf2);
    AttractReplay replay = std::move(attract.replay);
    const SpeechPhase press = attract.press;
    const int press_steps = attract.press_steps;
    const int movie_index = attract.movie_index;
    const bool two = attract.two;
    DemoCast2 cast2 = std::move(attract.cast2);
    attract = {};
    attract.movie_index = movie_index;
    attract.two = two;
    attract.cast2 = std::move(cast2);
    // after the third movie, game 2's demo. decomp2: submode_adv_logo_main_func (movieIndex == 3)
    if (part == AttractPart::movie && movie_index >= movie_parts) {
        part = AttractPart::demo2;
    }
    attract.splash2 = splash2;
    attract.shelf = std::move(shelf);
    attract.shelf2 = std::move(shelf2);
    attract.shelf2.game = Game::two;
    attract.part = part;
    attract.timer = ranking_steps;
    attract.logo_x = attract.last_logo_x = two ? 16 : 8; // decomp2: show_rank_title_logo's 16, 16
    if (part == AttractPart::ranking) {
        attract.replay = std::move(replay); // it plays on under them, PRESS START with it
        reset_replay_banner(attract.banner, two ? attract.shelf2 : attract.shelf, attract.replay.slot);
        attract.press = press;
        attract.press_steps = press_steps;
        return;
    }
    // PRESS START grows in again under the how-to and the replay. decomp: hud_show_press_start_textbox(0)
    attract.press = part == AttractPart::howto || part == AttractPart::replay || part == AttractPart::demo ||
                            part == AttractPart::movie
                        ? SpeechPhase::opening
                        : SpeechPhase::none;
    // decomp: submode_adv_info_init_func; no tutorial stage on the disc: the replay
    if (part == AttractPart::howto && !start_attract_howto(attract.howto, data, two ? Game::two : Game::one)) {
        attract.part = AttractPart::replay;
    }
    // decomp: submode_adv_demo_init_func; it fades itself in from black once its song is up
    if (part == AttractPart::demo) {
        if (!start_attract_demo(attract.demo, data)) {
            attract.part = AttractPart::none;
        }
        return;
    }
    // decomp2: submode_adv_demo_init_func: the movies start over after it. Its PRESS START is the
    // title's (create_titlescreen_press_start_sprites(0): title.cpp)
    if (part == AttractPart::demo2) {
        attract.press = SpeechPhase::none;
        attract.movie_index = 0;
        if (!start_attract_demo2(attract.demo2, data)) {
            attract.part = AttractPart::none;
        }
        return;
    }
    // decomp2: submode_adv_movie_init_func: the cutscene fades itself in from black once it's read
    if (part == AttractPart::movie) {
        return;
    }
    // decomp: submode_adv_logo_init_func: in over 30 (from the colour before); game 2's first logo
    // starts on its splash and fades itself. decomp: submode_adv_game_ready_init_func: in from black
    if (part != AttractPart::first_logo2) {
        start_screen_fade(fade, FadeKind::in, {0, 0, 0, 1}, 30);
    } else {
        fade = {};
    }
}

// what follows each part: game 1's loop is the title, the how-to, the replay and rankings, the
// opening demo, then the title; the logo comes only when there are no replays, then the demo. Game 2's: the title,
// the how-to, the replay and rankings, the AV logo, then a third of its movie or (after the third)
// its demo, then the title. decomp: adv.c's gameSubmodeRequests; decomp2: adv.c's
static AttractPart after(AttractPart part, bool two) {
    switch (part) {
    case AttractPart::howto:
        return AttractPart::replay;
    case AttractPart::replay:
        return AttractPart::ranking;
    case AttractPart::ranking:
        return two ? AttractPart::logo : AttractPart::demo;
    case AttractPart::logo:
        return two ? AttractPart::movie : AttractPart::demo; // decomp: submode_adv_logo_main_func's SMD_ADV_DEMO_INIT
    default:
        return AttractPart::none;
    }
}

// decomp: rnk_title_sprite_main: it rolls ahead of the top bar, gone once the bar is across
static void step_logo(TitleAttract& attract) {
    attract.last_logo_x = attract.logo_x;
    attract.last_logo_turn = attract.logo_turn;
    const float wipe = static_cast<float>(attract.two ? attract.ranking2.wipe : attract.ranking.wipe);
    attract.logo_gone = attract.logo_gone || wipe >= 640;
    if (128 + attract.logo_x > 640 - wipe) {
        attract.logo_x = 640 - wipe - 128;
        attract.logo_turn += 0x400;
    }
}

// game 2's tables on its timer. decomp2: submode_adv_ranking_main_func
static void step_ranking2_part(TitleAttract& attract) {
    attract.last2 = attract.ranking2;
    switch (attract.timer) {
    case 2520:
        open_ranking2(attract.ranking2, 0, true);
        break;
    case 90:
        close_replay_banner(attract.banner);
        break;
    case 1620:
        if (!attract.skipped) {
            open_ranking2(attract.ranking2, 1, true);
        }
        break;
    case 720:
        if (!attract.skipped) {
            open_ranking2(attract.ranking2, 2, true);
        }
        break;
    case 2160:
        if (!attract.skipped) {
            show_replay_banner(attract.banner, attract.shelf2, attract.replay.slot);
        }
        slide_out_ranking2(attract.ranking2);
        break;
    case 1260:
    case 360:
        slide_out_ranking2(attract.ranking2);
        break;
    case 2100:
    case 1200:
    case 300:
        close_ranking2(attract.ranking2, false);
        break;
    default:
        break;
    }
    step_ranking2(attract.ranking2);
    step_replay_banner(attract.banner, attract.shelf2, attract.replay.slot);
}

static bool step_ranking_part(TitleAttract& attract, ScreenFade& fade, GameData& data, View& view) {
    step_attract_replay(attract.replay, attract.two ? attract.shelf2 : attract.shelf, data, view, attract.timer);
    if (attract.two) {
        step_ranking2_part(attract);
        if (attract.timer == 30) {
            start_screen_fade(fade, FadeKind::out, {1, 1, 1, 1}, 30, true);
        }
        step_logo(attract);
        attract.timer -= 1;
        return attract.timer > 0;
    }
    attract.last = attract.ranking;
    switch (attract.timer) {
    case 2520:
        open_ranking(attract.ranking, 0, true);
        break;
    case 2160:
        if (!attract.skipped) { // decomp: submode_adv_ranking_main_func: u_show_some_ranking_sprite
            show_replay_banner(attract.banner, attract.shelf, attract.replay.slot);
        }
        [[fallthrough]];
    case 1260:
    case 360:
        for (RankingRow& row : attract.ranking.rows) {
            row.to = -562; // decomp: ranking_screen_slide_out
            row.next = -1;
        }
        break;
    case 2100:
    case 1200:
    case 300:
        close_ranking(attract.ranking, false);
        break;
    case 1620:
        if (!attract.skipped) {
            open_ranking(attract.ranking, 1, true);
        }
        break;
    case 720:
        if (!attract.skipped) {
            open_ranking(attract.ranking, 2, true);
        }
        break;
    case 90:
        close_replay_banner(attract.banner);
        break;
    case 30:
        start_screen_fade(fade, FadeKind::out, {1, 1, 1, 1}, 30, true); // to white, the song with it. decomp: u_play_music(30, 2)
        break;
    default:
        break;
    }
    step_ranking(attract.ranking);
    step_replay_banner(attract.banner, attract.shelf, attract.replay.slot);
    step_logo(attract);
    attract.timer -= 1;
    return attract.timer > 0;
}

// READY, GO and the first replay; none on the disc: the logo. decomp: submode_adv_game_ready_*,
// submode_adv_game_play_*
static bool step_replay_part(TitleAttract& attract, ScreenFade& fade, GameData& data, View& view) {
    ReplayShelf& shelf = attract.two ? attract.shelf2 : attract.shelf;
    if (!attract.replay.world && !start_attract_replay(attract.replay, shelf, data)) {
        start_title_attract(attract, AttractPart::logo, fade, data);
        return true;
    }
    attract.last = attract.ranking;
    step_logo(attract);
    return !step_attract_replay(attract.replay, shelf, data, view, 0);
}

// a third of the story's first chapter; 60 before its last scene ends, out to black over 60; then
// the title in from black. The next loop plays the next third. decomp2: adv_movie_init,
// adv_movie_main, adv_movie_next, submode_adv_movie_return_func
static bool step_movie(TitleAttract& attract, ScreenFade& fade, const Cutscene& cutscene) {
    if (cutscene.playing != movie_chapter) {
        return true; // not read yet: the title's black holds
    }
    if (attract.movie_steps == 0) {
        fade = {};
    }
    attract.movie_steps += 1;
    const int index = std::clamp(attract.movie_index, 0, movie_parts - 1);
    const int last = movie_last[index];
    const bool left = attract.movie_leaving >= 0 && --attract.movie_leaving < 0;
    if (cutscene.done || cutscene.scene > last || left) {
        attract.movie_index = index + 1; // after the third, the demo
        if (screen_fade_amount(fade) < 1) { // a fresh one would still be going: the title's fade in would turn it round
            start_screen_fade(fade, FadeKind::out, {0, 0, 0, 1}, 1);
        }
        return false;
    }
    if (!attract.movie_ending && cutscene.scene == last && cutscene.frame >= cutscene_scene(cutscene).length - 60) {
        attract.movie_ending = true;
        start_screen_fade(fade, FadeKind::out, {0, 0, 0, 1}, 60);
    }
    return true;
}

void close_title_attract(TitleAttract& attract) {
    attract.skipped = true;
    if (attract.part == AttractPart::howto) {
        close_attract_howto(attract.howto);
    }
    if (attract.part == AttractPart::ranking) {
        close_ranking(attract.ranking, false);
        close_ranking2(attract.ranking2, false);
        close_replay_banner(attract.banner);
    }
}

bool leave_title_attract(TitleAttract& attract, ScreenFade& fade) {
    if (attract.part == AttractPart::movie) {
        if (!attract.movie_ending && attract.movie_leaving < 0) {
            attract.movie_leaving = 30;
            start_screen_fade(fade, FadeKind::out, {0, 0, 0, 1}, 30);
        }
        return true;
    }
    if (attract.part == AttractPart::demo2) {
        leave_attract_demo2(attract.demo2, fade);
        return true;
    }
    return false;
}

int attract_movie(const TitleAttract& attract, int& first_scene) {
    if (attract.part != AttractPart::movie) {
        return -1;
    }
    first_scene = movie_first[std::clamp(attract.movie_index, 0, movie_parts - 1)];
    return movie_chapter;
}

// box 0: in over 30, out over 30 with the rest at the end
static void step_press_start(TitleAttract& attract) {
    attract.press_steps += 1;
    // ours: it goes as the rankings come, whose fifth row it would cover
    const bool ending = (attract.part == AttractPart::howto && attract.howto.timer == 30) ||
                        (attract.part == AttractPart::ranking && attract.timer == ranking_steps);
    if (ending && attract.press != SpeechPhase::none) {
        attract.press = SpeechPhase::closing;
        attract.press_steps = 0;
    } else if (attract.press == SpeechPhase::opening && attract.press_steps >= 30) {
        attract.press = SpeechPhase::shown;
        attract.press_steps = 0;
    } else if (attract.press == SpeechPhase::closing && attract.press_steps >= 30) {
        attract.press = SpeechPhase::none;
    }
}

static void draw_press_start(Canvas& canvas, const TitleAttract& attract) {
    static const std::string words = "b/Press Start";
    SpeechBox box;
    box.x = 320;
    box.y = 410;
    box.rows = 1;
    box.plain = true;
    box.thin = true;
    box.phase = attract.press;
    box.steps = static_cast<float>(attract.press_steps) + canvas.part;
    box.lines = std::span<const std::string>(&words, 1);
    box.typed = attract.press == SpeechPhase::shown ? 2 * attract.press_steps : -1;
    draw_speech_box(canvas, box);
}

bool step_title_attract(TitleAttract& attract, ScreenFade& fade, Audio& audio, bool start, GameData& data,
                        View& view, const Cutscene& cutscene) {
    attract.last_logo = attract.logo;
    if (attract.part != AttractPart::first_logo2 && attract.part != AttractPart::logo) {
        step_press_start(attract);
    }
    if (attract.part == AttractPart::first_logo2) {
        const FirstLogoEnd end = step_first_logo2(attract.first_logo2, audio, fade, start);
        if (end == FirstLogoEnd::title) {
            start_screen_fade(fade, FadeKind::out, {0, 0, 0, 1}, 1); // the title comes in from black
        }
        // then game 2's demo. decomp2: adv_first_logo_main's ADV2_DEMO_INIT
        if (end == FirstLogoEnd::done) {
            start_title_attract(attract, AttractPart::demo2, fade, data);
            return attract.part != AttractPart::none;
        }
        return end == FirstLogoEnd::going;
    }
    const bool going = attract.part == AttractPart::logo     ? step_av_logo(attract.logo, audio, fade, start)
                       : attract.part == AttractPart::howto  ? step_attract_howto(attract.howto, data, view, fade)
                       : attract.part == AttractPart::replay ? step_replay_part(attract, fade, data, view)
                       : attract.part == AttractPart::demo   ? step_attract_demo(attract.demo, data, view, fade)
                       : attract.part == AttractPart::movie  ? step_movie(attract, fade, cutscene)
                       : attract.part == AttractPart::demo2  ? step_attract_demo2(attract.demo2, attract.cast2, data, view, fade)
                                                             : step_ranking_part(attract, fade, data, view);
    if (going) {
        return true;
    }
    const AttractPart next = after(attract.part, attract.two);
    attract.howto = {};
    attract.demo = {};
    attract.demo2 = {};
    if (next == AttractPart::none) {
        attract.replay = {};
        return false;
    }
    start_title_attract(attract, next, fade, data);
    return true;
}

// the makers' names along the bottom, and SEGA's at the left. Under the rankings it is only the
// names, slid along by the bars: off right as they open, in from the left as they close.
// decomp: hud_show_adv_copyright_info, copyright_sprite_draw; decomp2: create_copyright_text_sprites
// (game 2's words, with game 1's pictures)
static void draw_copyright(Canvas& canvas, bool rankings, float wipe, bool two = false) {
    const std::string_view owners = two ? "AMUSEMENT VISION/SEGA,2001,2002" : "AMUSEMENT VISION,LTD./SEGA,2001";
    // decomp2: create_copyright_text_sprites: game 2's own (C) and SEGA AV pictures
    const Bitmap mark_picture = two ? static_cast<Bitmap>((bank_com2 << 8) + 0x0D) : bmp_com_copyright_02;
    const Bitmap sega_picture = two ? static_cast<Bitmap>((bank_com2 << 8) + 0x52) : bmp_com_str_sega;
    const auto names = [&](float x, float y) {
        Look mark;
        mark.x = x;
        mark.y = y;
        mark.align = Align::left_bottom;
        draw_bitmap(canvas, mark_picture, mark);
        mark.x += static_cast<float>(find_picture(canvas, mark_picture).width) + 6;
        draw_text(canvas, Font::asc_8x16, owners, mark);
    };
    if (!rankings) {
        names(357, 463);
        Look sega;
        sega.x = 16;
        sega.y = 462;
        sega.align = Align::left_bottom;
        draw_bitmap(canvas, sega_picture, sega);
        return;
    }
    if (wipe > 0) {
        names(997 - wipe, 446);
    }
    if (wipe < 640) {
        names(wipe + 357, 463);
    }
}

const World* attract_world(const TitleAttract& attract) {
    if (attract.part == AttractPart::howto) {
        return attract.howto.world.get();
    }
    if (attract.part == AttractPart::demo) {
        return attract.demo.world.get();
    }
    if (attract.part == AttractPart::demo2) {
        return attract.demo2.world.get();
    }
    const bool shown = attract.part == AttractPart::replay || attract.part == AttractPart::ranking;
    return shown ? attract.replay.world.get() : nullptr;
}

bool title_stood(int idle) {
    return idle >= title_stands;
}

static void draw_rank_logo(Canvas& canvas, const TitleAttract& attract, float alpha);

void draw_title_attract(Canvas& canvas, TitleAttract& attract, const Records& records, const StageThings& things,
                        float alpha) {
    const ModelId av_ball = things.av_ball;
    if (attract.part == AttractPart::howto) {
        draw_attract_howto(canvas, attract.howto, things);
        draw_copyright(canvas, false, 0, attract.two);
        draw_press_start(canvas, attract);
        return;
    }
    // decomp: submode_adv_demo_init_func's hud_show_press_start_textbox(0), hud_show_adv_copyright_info(0);
    // decomp2: adv_movie_init's (box 3: the same box)
    if (attract.part == AttractPart::demo) {
        draw_attract_demo(canvas, attract.demo, things);
    }
    if (attract.part == AttractPart::demo || attract.part == AttractPart::movie) {
        draw_copyright(canvas, false, 0, attract.part == AttractPart::movie);
        draw_press_start(canvas, attract);
        return;
    }
    // decomp2: g_something_w_adv_demo_init's create_copyright_text_sprites(0)
    if (attract.part == AttractPart::demo2) {
        draw_attract_demo2(canvas, attract.demo2, attract.cast2, alpha);
        draw_copyright(canvas, false, 0, true);
        return;
    }
    if (attract.part == AttractPart::first_logo2) {
        draw_first_logo2(canvas, attract.first_logo2, attract.splash2);
        return;
    }
    if (attract.part == AttractPart::logo) {
        draw_av_logo_scene(canvas.frame, av_ball, attract.last_logo, attract.logo, alpha);
        draw_av_logo_sprites(canvas, attract.last_logo, attract.logo, alpha);
        return;
    }
    // READY over the fly-in, GO as the ball starts. decomp: hud_show_ready_banner(120), hud_show_go_banner(60)
    const AttractReplay& replay = attract.replay;
    if (replay.world && replay.ready > 0) {
        draw_ready_banner(canvas, static_cast<float>(replay.since_ready) + alpha);
    }
    if (replay.world && replay.since_go >= 0 && replay.since_go < 60) {
        draw_go_banner(canvas, static_cast<float>(replay.since_go) + alpha);
    }
    if (attract.two) {
        // decomp2: its rankings re-make the copyright where it stood (hud_show_adv_copyright_info at 2520)
        static const Ranking2Tables tables2 = default_ranking2_tables();
        draw_ranking2(canvas, attract.last2, attract.ranking2, alpha, tables2);
        const float wipe2 = static_cast<float>(attract.last2.wipe) +
                            static_cast<float>(attract.ranking2.wipe - attract.last2.wipe) * alpha;
        draw_replay_banner(canvas, attract.banner, alpha, wipe2);
        draw_copyright(canvas, false, 0, true);
        draw_press_start(canvas, attract);
        draw_rank_logo(canvas, attract, alpha);
        return;
    }
    RankingTables tables{};
    for (std::size_t t = 0; t < 3; ++t) {
        for (std::size_t i = 0; i < 5; ++i) {
            const RecordRow& from = records.course1[t][i];
            NameTableRow& row = tables[t][i];
            std::snprintf(row.name, sizeof row.name, "%.3s", from.name.c_str());
            row.score = from.value;
            row.floor = from.floor;
            row.extra = from.extra;
        }
    }
    draw_ranking(canvas, attract.last, attract.ranking, alpha, tables);
    const float wipe = static_cast<float>(attract.last.wipe) +
                       static_cast<float>(attract.ranking.wipe - attract.last.wipe) * alpha;
    draw_replay_banner(canvas, attract.banner, alpha, wipe);
    draw_copyright(canvas, attract.part == AttractPart::ranking, wipe);
    draw_press_start(canvas, attract);
    draw_rank_logo(canvas, attract, alpha);
}

// the game's logo in the corner, rolled off by the top bar. decomp: show_rank_title_logo (decomp2's
// is its own picture at 16, 16)
static void draw_rank_logo(Canvas& canvas, const TitleAttract& attract, float alpha) {
    if (attract.logo_gone) {
        return;
    }
    const float x = attract.last_logo_x + (attract.logo_x - attract.last_logo_x) * alpha;
    const float turn = static_cast<float>(attract.last_logo_turn) +
                       static_cast<float>(attract.logo_turn - attract.last_logo_turn) * alpha;
    const Bitmap picture = attract.two ? static_cast<Bitmap>((bank_rnk2 << 8) + 0x0C) : bmp_rnk_monkeyball_logo;
    const Picture size = find_picture(canvas, picture);
    Look logo;
    logo.x = x + static_cast<float>(size.width) / 2;
    logo.y = (attract.two ? 16.0f : 8.0f) + static_cast<float>(size.height) / 2;
    logo.align = Align::centre;
    logo.turn = -turn * 360.0f / 65536.0f;
    draw_bitmap(canvas, picture, logo);
}
