// Monkey Baseball's HUD score: the score, the batter's plate and the inning while a pitch is readied,
// the runs large while they come in, and the result. decomp2: bb_sprite.c (bb_score_show, runs_show,
// run_show, run_draw, bb_final_show, final_draw)
#include "screens/baseball_hud.hpp"
#include "screens/baseball_hud_ids.hpp"

namespace {

float sq(float x) {
    return x * x;
}

BaseballSprite& at(BaseballHud& hud, int i) {
    return hud.sprites[static_cast<std::size_t>(i)];
}

void place(BaseballSprite& s, float x, float y) {
    s.x = x;
    s.y = y;
}

void size(BaseballSprite& s, float x, float y) {
    s.scale_x = x;
    s.scale_y = y;
}

// decomp2: sprite_flash_scaled
void flash_scaled(const BaseballHud& hud, BaseballSprite& s, float t) {
    s.add = static_cast<float>(static_cast<std::uint8_t>(255.0f * t)) / 255.0f;
    s.scale_x = s.scale_y = hud.run_scale * (1.0f + 0.1f * (t * t));
}

// a plate with 1P, 2P or COM; 3P to 8P as words
void plate(BaseballSprite& s, const std::uint16_t (&bitmaps)[3], int player) {
    s.bitmap = bitmaps[player < 3 ? player : 1];
    s.player = static_cast<std::uint8_t>(player >= 3 ? player : 0);
}

} // namespace

// the score at the bottom right (the side at bat's bigger), the batter's plate and face at the left, the
// inning at the right. decomp2: bb_score_show
void score_show(BaseballHud& hud) {
    static constexpr std::uint16_t teams[4] = {bb_main_aiai, bb_main_meemee, bb_main_baby, bb_main_gongon};
    static constexpr std::uint16_t faces[4] = {15, 32, 51, 3}; // of game 2's common bank
    static constexpr std::uint16_t players[3] = {bb_main_com, bb_main_1p, bb_main_2p};
    make_sprites(hud, spr_score, hud.inning < 10 ? 14 : 15);
    const bool top = hud.is_top != 0;
    int n = spr_score;
    for (int i = 0; i < 2; ++i) {
        BaseballSprite& ones = at(hud, n);
        BaseballSprite& tens = at(hud, n + 1);
        ones.bitmap = static_cast<std::uint16_t>(hud.runs[0][static_cast<std::size_t>(i)] % 10 + bb_runs_0);
        tens.bitmap = static_cast<std::uint16_t>(hud.runs[0][static_cast<std::size_t>(i)] / 10 + bb_runs_0);
        const bool big = (i == 0) == top;
        const float k = big ? 0.6f : 0.33333334f;
        if (i == 0) {
            place(ones, top ? 482 : 450, top ? 414 : 426);
            place(tens, top ? 432 : 422, top ? 414 : 426);
        } else {
            place(ones, top ? 596 : 604, top ? 426 : 414);
            place(tens, top ? 568 : 554, top ? 426 : 414);
        }
        size(ones, k, k);
        size(tens, k, k);
        ones.wide_x = tens.wide_x = 544;
        n += 2;
    }
    BaseballSprite* s = &at(hud, n++);
    s->bitmap = bb_runs_hyphen;
    place(*s, top ? 528 : 498, 418);
    size(*s, 0.5f, 0.5f);
    s->wide_x = 544;
    s = &at(hud, n++);
    plate(*s, players, hud.player[0]);
    place(*s, top ? 466 : 442, top ? 372 : 396);
    s->wide_x = 544;
    s = &at(hud, n++);
    plate(*s, players, hud.player[1]);
    place(*s, 590, top ? 396 : 374);
    s->wide_x = 544;
    s = &at(hud, n++);
    s->bitmap = bb_batter_panel;
    s->depth = 0.2f;
    place(*s, 76, 312);
    s->wide_x = 96;
    s = &at(hud, n++);
    s->bitmap = static_cast<std::uint16_t>(hud.batter + bb_batter_number_1);
    place(*s, 40, 343);
    s->wide_x = 96;
    s = &at(hud, n++);
    s->bitmap = teams[hud.batter_team & 3];
    place(*s, 86, 343);
    s->wide_x = 96;
    s = &at(hud, n++);
    s->bitmap = faces[hud.batter_team & 3];
    place(*s, 76, 302);
    size(*s, 0.6f, 0.4f);
    s->wide_x = 96;
    s = &at(hud, n++);
    s->depth = 0.2f;
    s->bitmap = hud.inning < 10 ? bb_inning_1digit : bb_inning;
    place(*s, hud.inning < 10 ? 560 : 552, 340);
    s->wide_x = 544;
    s = &at(hud, n++);
    s->bitmap = top ? bb_top : bb_bottom;
    place(*s, 582, 350);
    s->wide_x = 544;
    s = &at(hud, n++);
    s->bitmap = static_cast<std::uint16_t>(hud.inning % 10 + bb_inning_0);
    place(*s, 518, 324);
    s->wide_x = 544;
    if (hud.inning >= 10) {
        s = &at(hud, n);
        s->bitmap = static_cast<std::uint16_t>(hud.inning / 10 + bb_inning_0);
        place(*s, 488, 324);
        s->wide_x = 544;
    }
}

// the runs, large, while they come in. decomp2: runs_show
void runs_show(BaseballHud& hud) {
    make_sprites(hud, spr_score, 5);
    for (int i = 0; i < 2; ++i) {
        const int runs = hud.runs[0][static_cast<std::size_t>(i)];
        BaseballSprite& ones = at(hud, spr_score + i * 2);
        BaseballSprite& tens = at(hud, spr_score + i * 2 + 1);
        ones.bitmap = static_cast<std::uint16_t>(runs % 10 + bb_runs_0);
        place(ones, i == 0 ? 236 : 492, 400);
        tens.bitmap = static_cast<std::uint16_t>(runs / 10 + bb_runs_0);
        place(tens, i == 0 ? 156 : 412, 400);
        if (runs < 10) {
            ones.align = 7;
            tens.y = 640;
        }
    }
    BaseballSprite& dash = at(hud, spr_score + 4);
    dash.bitmap = bb_runs_hyphen;
    dash.depth = 0.2f;
    place(dash, 320, 404);
}

// one run more: the side at bat's runs flash and count up. decomp2: run_show, run_draw
void run_show(BaseballHud& hud) {
    hud.run_scale = at(hud, spr_score + (hud.is_top ? 0 : 2)).scale_x;
    hud.timer = 16;
}

bool run_main(BaseballHud& hud) {
    const int side = hud.is_top ? 0 : 1;
    BaseballSprite& ones = at(hud, spr_score + side * 2);
    BaseballSprite& tens = at(hud, spr_score + side * 2 + 1);
    switch (hud.step) {
    case 0: {
        const float t = 1 - static_cast<float>(hud.timer) / 16;
        flash_scaled(hud, ones, t);
        flash_scaled(hud, tens, t);
        if (hud.timer == 0) {
            const int runs = ++hud.runs[0][static_cast<std::size_t>(side)];
            ones.bitmap = static_cast<std::uint16_t>(runs % 10 + bb_runs_0);
            tens.bitmap = static_cast<std::uint16_t>(runs / 10 + bb_runs_0);
            if (runs >= 10) {
                ones.align = 4;
                tens.y = ones.y;
            }
            hud.timer = 16;
            hud.step += 1;
        }
        return true;
    }
    case 1: {
        const float t = static_cast<float>(hud.timer) / 16;
        flash_scaled(hud, ones, t);
        flash_scaled(hud, tens, t);
        return hud.timer != 0;
    }
    default: return false;
    }
}

// the winner and WIN (or DRAW) drop in and flash; the final score rises. decomp2: bb_final_show, final_draw
void final_show(BaseballHud& hud) {
    static constexpr std::uint16_t players[3] = {bb_end_com, bb_end_1p, bb_end_2p};
    const bool draw = hud.runs[0][0] == hud.runs[0][1];
    const int winner = hud.player[hud.runs[0][0] > hud.runs[0][1] ? 0 : 1];
    make_sprites(hud, spr_call, 2);
    BaseballSprite& who = at(hud, spr_call);
    plate(who, players, winner);
    place(who, winner == 0 ? 216 : 224, -256);
    BaseballSprite& word = at(hud, spr_call + 1);
    word.bitmap = draw ? bb_end_draw : bb_end_win;
    place(word, draw ? 320 : winner == 0 ? 416 : 376, -256);
    make_sprites(hud, spr_score, 5);
    for (int i = 0; i < 2; ++i) {
        const int runs = hud.runs[0][static_cast<std::size_t>(i)];
        BaseballSprite& ones = at(hud, spr_score + i * 2);
        BaseballSprite& tens = at(hud, spr_score + i * 2 + 1);
        ones.bitmap = static_cast<std::uint16_t>(runs % 10 + bb_runs_0);
        place(ones, i == 0 ? 236 : 492, 640);
        if (runs < 10) {
            ones.align = 7;
            tens.bitmap = 0;
        } else {
            tens.bitmap = static_cast<std::uint16_t>(runs / 10 + bb_runs_0);
            place(tens, i == 0 ? 156 : 412, 640);
        }
    }
    BaseballSprite& dash = at(hud, spr_score + 4);
    dash.bitmap = bb_runs_hyphen;
    dash.depth = 0.2f;
    place(dash, 320, 640);
    hud.timer = 16;
}

bool final_main(BaseballHud& hud) {
    static constexpr int times[4] = {16, 16, 16, 32};
    const float timer = static_cast<float>(hud.timer);
    switch (hud.step) {
    case 0:
        if (hud.runs[0][0] == hud.runs[0][1]) {
            hud.step = 1;
        }
        [[fallthrough]];
    case 1: at(hud, spr_call + hud.step).y = 96 - 0.5625f * sq(timer); break;
    case 2:
    case 3: {
        const float t = hud.step == 2 ? 1 - timer / 16 : timer / 16;
        flash_sprite(at(hud, spr_call), t);
        flash_sprite(at(hud, spr_call + 1), t);
        break;
    }
    case 4: {
        const float y = 400 + 0.140625f * sq(timer);
        for (int i = 0; i < 4; ++i) {
            at(hud, spr_score + i).y = y;
        }
        at(hud, spr_score + 4).y = 4 + y;
        if (hud.timer == 0) {
            return false;
        }
        break;
    }
    default: break;
    }
    if (hud.timer == 0) {
        hud.timer = times[hud.step++];
    }
    return true;
}

