// Monkey Baseball's HUD calls, each made by its show and moved a step at a time by its main: the count,
// PLAY BALL, STRIKE, BALL, OUT, FOUL, the hits, HOME RUN, the score and the batter, the runs, GAME SET and
// the result. English only (the Japanese count and called game aren't). decomp2: bb_sprite.c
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

constexpr int count_most[3] = {3, 4, 3};

// the panel and the lamps; `extra` the one with one more lit than counted (it blinks). decomp2: count_move
void count_move(BaseballHud& hud, float x, float y, int extra) {
    static constexpr float rows[3] = {0, -32, 32}; // strikes, balls, outs
    if (!at(hud, spr_count).bitmap) {
        return;
    }
    place(at(hud, spr_count), x, y);
    int n = spr_count + 1;
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < count_most[i] - 1; ++j, ++n) {
            const bool lit = j < hud.count[static_cast<std::size_t>(i)] + (i == extra ? 1 : 0);
            place(at(hud, n), lit ? 32 + x + 32 * static_cast<float>(j) : -256, y + rows[i]);
        }
    }
}

// decomp2: count_show
void count_show(BaseballHud& hud) {
    make_sprites(hud, spr_count, 8);
    static constexpr std::uint16_t bitmaps[8] = {bb_count_bso, bb_count_red, bb_count_red, bb_count_green,
                                                 bb_count_green, bb_count_green, bb_count_yellow, bb_count_yellow};
    for (int i = 0; i < 8; ++i) {
        at(hud, spr_count + i).wide_x = 96;
        at(hud, spr_count + i).bitmap = bitmaps[i];
    }
    count_move(hud, 32, 410, -1);
}

// PLAY BALL drops in, flashes and fades. decomp2: start_show, start_draw
void start_show(BaseballHud& hud) {
    make_sprites(hud, spr_call, 1);
    at(hud, spr_call).bitmap = bb_play_ball;
    place(at(hud, spr_call), 320, 640);
    hud.timer = 32;
}

bool start_main(BaseballHud& hud) {
    static constexpr int times[5] = {8, 16, 16, 8, 16};
    BaseballSprite& s = at(hud, spr_call);
    const float t = static_cast<float>(hud.timer);
    switch (hud.step) {
    case 0:
        place(s, 320, 240 + 0.1171875f * sq(t));
        size(s, 1 - t / 32, 1 - t / 32);
        break;
    case 2: flash_sprite(s, 1 - t / 16); break;
    case 3: flash_sprite(s, t / 16); break;
    case 5:
        s.opacity = t / 16;
        if (hud.timer == 0) {
            free_sprites(hud, spr_call, 1);
            return false;
        }
        break;
    default: break;
    }
    if (hud.timer == 0) {
        hud.timer = times[hud.step++];
    }
    return true;
}

// STRIKE, BALL or OUT grows, its lamp blinks and lights; the last becomes FOUR BALL or CHANGE.
// decomp2: count_call_show, bb_count_call_draw
void count_call_show(BaseballHud& hud) {
    static constexpr std::uint16_t words[3] = {bb_strike, bb_ball, bb_out};
    make_sprites(hud, spr_call, 1);
    BaseballSprite& s = at(hud, spr_call);
    s.bitmap = words[hud.call - 0x20];
    place(s, 320, 200);
    size(s, 0, 0);
    hud.timer = 16;
}

bool count_call_main(BaseballHud& hud) {
    static constexpr std::uint16_t lasts[2] = {bb_ball_four, bb_change};
    static constexpr int times[5] = {48, 32, 16, 16, 128};
    BaseballSprite& s = at(hud, spr_call);
    const int kind = hud.call - 0x20;
    const float t = static_cast<float>(hud.timer);
    std::size_t k = static_cast<std::size_t>(kind);
    switch (hud.step) {
    case 0:
        s.scale_x = s.scale_y = 1 - sq(t) / 256;
        if (hud.timer == 0) {
            if (hud.call == 0x22) {
                hud.count[0] = hud.count[1] = 0;
            }
            if (kind < 2 && hud.count[k] >= count_most[kind] - 1) {
                hud.timer = 8;
                hud.step += 1;
            }
        }
        break;
    case 1:
        count_move(hud, 32, 410, hud.timer / 8 % 2 != 0 ? kind : -1);
        if (hud.timer == 0) {
            hud.count[k] += 1;
        }
        break;
    case 2:
        count_move(hud, 32, 410, -1);
        if (hud.timer == 0) {
            if (hud.count[k] < count_most[kind] || (hud.call == 0x22 && hud.game_over)) {
                free_sprites(hud, spr_call, 1);
                return false;
            }
            if (hud.call == 0x20) {
                show_baseball_hud(hud, 0x22);
                return false;
            }
        }
        break;
    case 3:
        s.scale_y = sq(t) / 256;
        if (hud.timer == 0) {
            s.bitmap = lasts[kind - 1];
        }
        break;
    case 4: s.scale_y = 1 - sq(t) / 256; break;
    case 5:
        if (hud.timer == 0) {
            free_sprites(hud, spr_call, 1);
            return false;
        }
        break;
    default: break;
    }
    if (hud.timer == 0) {
        hud.timer = times[hud.step++];
    }
    return true;
}

// FOUL grows at the bottom and stays a moment. decomp2: foul_show, foul_draw
void foul_show(BaseballHud& hud) {
    make_sprites(hud, spr_call, 1);
    BaseballSprite& s = at(hud, spr_call);
    s.bitmap = bb_foul;
    place(s, 320, 384);
    size(s, 0, 0);
    hud.timer = 16;
}

bool foul_main(BaseballHud& hud) {
    BaseballSprite& s = at(hud, spr_call);
    switch (hud.step) {
    case 0:
        s.scale_x = s.scale_y = 1 - sq(static_cast<float>(hud.timer)) / 256;
        if (hud.timer == 0) {
            hud.timer = 128;
            hud.step += 1;
        }
        return true;
    case 1:
        if (hud.timer == 0) {
            free_sprites(hud, spr_call, 1);
            return false;
        }
        return true;
    default: return false;
    }
}

// 1BASE HIT, 2BASE HIT, 3BASE HIT grow, flash and stay. decomp2: hit_show, hit_draw
void hit_show(BaseballHud& hud) {
    static constexpr std::uint16_t words[3] = {bb_1base_hit, bb_2base_hit, bb_3base_hit};
    make_sprites(hud, spr_call, 1);
    BaseballSprite& s = at(hud, spr_call);
    s.bitmap = words[hud.call - 0x24];
    place(s, 320, 384);
    size(s, 0, 0);
    hud.timer = 16;
}

bool hit_main(BaseballHud& hud) {
    static constexpr int times[3] = {16, 16, 128};
    BaseballSprite& s = at(hud, spr_call);
    const float t = static_cast<float>(hud.timer);
    switch (hud.step) {
    case 0: s.scale_x = s.scale_y = 1 - sq(t) / 256; break;
    case 1: flash_sprite(s, 1 - t / 16); break;
    case 2: flash_sprite(s, t / 16); break;
    case 3:
        if (hud.timer == 0) {
            free_sprites(hud, spr_call, 1);
            return false;
        }
        break;
    default: return false;
    }
    if (hud.timer == 0) {
        hud.timer = times[hud.step++];
    }
    return true;
}

// HOME RUN rises from below, flashes; later it goes up to the middle. decomp2: homerun_show, homerun_draw,
// homerun_move_draw
void homerun_show(BaseballHud& hud) {
    make_sprites(hud, spr_call, 1);
    BaseballSprite& s = at(hud, spr_call);
    s.bitmap = bb_home_run;
    place(s, 320, 512);
    size(s, 0, 0);
    hud.timer = 32;
}

bool homerun_main(BaseballHud& hud) {
    static constexpr int times[3] = {8, 16, 16};
    BaseballSprite& s = at(hud, spr_call);
    const float t = static_cast<float>(hud.timer);
    switch (hud.step) {
    case 0:
        s.y = 384 + 0.125f * sq(t);
        s.scale_x = s.scale_y = 1 - t / 32;
        break;
    case 2: flash_sprite(s, 1 - t / 16); break;
    case 3:
        flash_sprite(s, t / 16);
        if (hud.timer == 0) {
            return false;
        }
        break;
    default: break;
    }
    if (hud.timer == 0) {
        hud.timer = times[hud.step++];
    }
    return true;
}

bool homerun_move_main(BaseballHud& hud) {
    at(hud, spr_call).y = 240 + 0.5625f * sq(static_cast<float>(hud.timer));
    return hud.timer > 0;
}

// GAME SET drops in as the count slides off; by the mercy rule, 10RUN MERCY RULE fades in over it.
// decomp2: game_set_show, game_set_draw, bb_mercy_draw
void game_set_show(BaseballHud& hud) {
    make_sprites(hud, spr_call, 2);
    BaseballSprite& s = at(hud, spr_call);
    s.bitmap = bb_game_set;
    place(s, 320, 240);
    size(s, 0, 0);
    BaseballSprite& mercy = at(hud, spr_call + 1);
    mercy.bitmap = bb_10run_mercy_rule;
    place(mercy, 320, 40);
    mercy.opacity = 0;
    hud.timer = 32;
}

void game_set_drop(BaseballHud& hud) {
    const float t = static_cast<float>(hud.timer);
    BaseballSprite& s = at(hud, spr_call);
    place(s, 320, 96 + 0.140625f * sq(t));
    size(s, 1 - t / 32, 1 - t / 32);
    count_move(hud, 32 - 0.125f * sq(32 - t), 410, -1);
    if (hud.timer == 0) {
        free_sprites(hud, spr_count, 8);
    }
}

bool game_set_main(BaseballHud& hud) {
    game_set_drop(hud);
    return hud.timer != 0;
}

bool mercy_main(BaseballHud& hud) {
    static constexpr int times[3] = {16, 16, 16};
    BaseballSprite& mercy = at(hud, spr_call + 1);
    const float t = static_cast<float>(hud.timer);
    switch (hud.step) {
    case 0: game_set_drop(hud); break;
    case 1: mercy.opacity = 1 - t / 16; break;
    case 2: flash_sprite(mercy, 1 - t / 16); break;
    case 3:
        flash_sprite(mercy, t / 16);
        if (hud.timer == 0) {
            return false;
        }
        break;
    default: break;
    }
    if (hud.timer == 0) {
        hud.timer = times[hud.step++];
    }
    return true;
}

// decomp2: clear_show
void clear_show(BaseballHud& hud) {
    for (int i = 2; i < baseball_hud_calls; ++i) {
        hud.timers[static_cast<std::size_t>(i)] = 0;
    }
    free_sprites(hud, 0, baseball_hud_sprites);
}

} // namespace

void make_sprites(BaseballHud& hud, int first, int count) {
    for (int i = first; i < first + count && i < baseball_hud_sprites; ++i) {
        hud.sprites[static_cast<std::size_t>(i)] = {};
        hud.sprites[static_cast<std::size_t>(i)].bitmap = bb_placeholder;
    }
}

void free_sprites(BaseballHud& hud, int first, int count) {
    for (int i = first; i < first + count && i < baseball_hud_sprites; ++i) {
        hud.sprites[static_cast<std::size_t>(i)].bitmap = 0;
        hud.sprites[static_cast<std::size_t>(i)].line = -1;
    }
}

// white and bigger, t 0 to 1. decomp2: sprite_flash
void flash_sprite(BaseballSprite& s, float t) {
    s.add = static_cast<float>(static_cast<std::uint8_t>(255.0f * t)) / 255.0f;
    s.scale_x = s.scale_y = 1.0f + 0.1f * (t * t);
}

// decomp2: bb_sprite_show
bool show_baseball_hud(BaseballHud& hud, int call) {
    if (call <= 0 || call >= baseball_hud_calls || hud.timers[static_cast<std::size_t>(call)] > 0) {
        return false;
    }
    hud.steps[static_cast<std::size_t>(call)] = 0;
    hud.timer = 0;
    hud.step = 0;
    hud.call = call;
    switch (call) {
    case 1: clear_show(hud); break;
    case 0x1D: board_show(hud); break;
    case 0x1E: start_show(hud); break;
    case 0x1F: count_show(hud); break;
    case 0x20:
    case 0x21:
    case 0x22: count_call_show(hud); break;
    case 0x23: foul_show(hud); break;
    case 0x24:
    case 0x25:
    case 0x26: hit_show(hud); break;
    case 0x27: homerun_show(hud); break;
    case 0x28: hud.timer = 16; break;
    case 0x29: score_show(hud); break;
    case 0x2A: runs_show(hud); break;
    case 0x2B: run_show(hud); break;
    case 0x2C: hud.timer = 32; break;
    case 0x2D: title_show(hud); break;
    case 0x2F: hud.timer = 32; break;
    case 0x30:
    case 0x31: game_set_show(hud); break;
    case 0x32: final_show(hud); break;
    case 0x33:
    case 0x34: map_show(hud); break;
    case 0x35: map_move(hud); break;
    case 0x36:
    case 0x37:
        map_show(hud);
        hud.timer = 16;
        break;
    case 0x38: lot_show(hud); break;
    case 0x39: lot_set_text(hud, hud.lot_text); break;
    case 0x3A: hud.timer = 16; break;
    default: break;
    }
    hud.timers[static_cast<std::size_t>(call)] = hud.timer;
    return true;
}

// decomp2: bb_sprite_draw
void move_baseball_hud(BaseballHud& hud) {
    for (int i = 0; i < baseball_hud_calls; ++i) {
        const std::size_t k = static_cast<std::size_t>(i);
        if (hud.timers[k] == 0) {
            continue;
        }
        hud.call = i;
        hud.step = hud.steps[k];
        hud.timer = hud.timers[k] - 1;
        bool going = true;
        switch (i) {
        case 0x1E: going = start_main(hud); break;
        case 0x20:
        case 0x21:
        case 0x22: going = count_call_main(hud); break;
        case 0x23: going = foul_main(hud); break;
        case 0x24:
        case 0x25:
        case 0x26: going = hit_main(hud); break;
        case 0x27: going = homerun_main(hud); break;
        case 0x28: going = homerun_move_main(hud); break;
        case 0x2B: going = run_main(hud); break;
        case 0x2C: going = board_hide_main(hud); break;
        case 0x2D: going = title_main(hud); break;
        case 0x2F: going = title_hide_main(hud); break;
        case 0x30: going = game_set_main(hud); break;
        case 0x31: going = mercy_main(hud); break;
        case 0x32: going = final_main(hud); break;
        case 0x36:
        case 0x37: going = map_zoom_main(hud); break;
        case 0x38: going = lot_main(hud); break;
        case 0x3A: going = lot_hide_main(hud); break;
        default: break;
        }
        hud.steps[k] = hud.step;
        hud.timers[k] = going ? hud.timer : 0;
    }
}
