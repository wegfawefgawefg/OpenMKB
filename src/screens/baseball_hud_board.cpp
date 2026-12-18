// Monkey Baseball's HUD boards: the scoreboard at the change, the title, the map at the top right and the
// draw's text. decomp2: bb_sprite.c (bb_board_*, title_*, bb_map_move, map_*, lot_*), bb_sprite_text.inc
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

int runs_at(const BaseballHud& hud, int inning, int side) {
    return hud.runs[static_cast<std::size_t>(inning)][static_cast<std::size_t>(side)];
}

// the bottom side won without batting its last: an X there
bool won_unbatted(const BaseballHud& hud, int j) {
    return j >= hud.inning_count && (j == 12 || runs_at(hud, j + 1, 1) < 0) && runs_at(hud, 0, 1) > runs_at(hud, 0, 0);
}

// decomp2: bb_board_move
void board_move(BaseballHud& hud, float x, float y) {
    int n = spr_board;
    place(at(hud, n++), x, y);
    place(at(hud, n++), x - 256, y - 18);
    place(at(hud, n++), x - 256, 40 + y);
    for (int i = 0; i < 12; ++i) {
        place(at(hud, n++), x - 204 + 38 * static_cast<float>(i), y - 59);
    }
    for (int i = 0; i < 2; ++i) {
        for (int j = 0; j < 13; ++j) {
            const int runs = runs_at(hud, j, i);
            const float cx = x + (j == 0 ? 256.0f : -205.0f + 38.0f * static_cast<float>(j - 1));
            if (runs >= 0) {
                const bool two = runs >= 10 || (i == 1 && won_unbatted(hud, j));
                for (int k = two ? 2 : 1; k > 0; --k) {
                    place(at(hud, n++), cx, y - 18 + 58 * static_cast<float>(i));
                }
            } else if (i == 1 && j >= hud.inning_count && runs_at(hud, j, 0) >= 0 &&
                       runs_at(hud, 0, 1) > runs_at(hud, 0, 0)) {
                place(at(hud, n), cx, 58 + (y - 18));
            }
        }
    }
}

// a plate with 1P, 2P or COM; 3P to 8P as words
void plate(BaseballSprite& s, int player) {
    static constexpr std::uint16_t players[3] = {bb_title_com, bb_title_1p, bb_title_2p};
    s.bitmap = players[player < 3 ? player : 1];
    s.player = static_cast<std::uint8_t>(player >= 3 ? player : 0);
}

// decomp2: title_move
void title_move(BaseballHud& hud, float t) {
    int n = spr_board;
    at(hud, n++).y = 96 - 224 * t;
    at(hud, n++).y = 96 - 224 * t;
    BaseballSprite& vs = at(hud, n++);
    vs.scale_x = vs.scale_y = 1 - t;
    float x = 144 - 304 * t;
    at(hud, n++).x = x;
    at(hud, n++).x = x - 80;
    at(hud, n++).x = 28 + x;
    x = 496 + 304 * t;
    at(hud, n++).x = x;
    at(hud, n++).x = 80 + x;
    at(hud, n).x = x - 28;
}

void lot_move(BaseballHud& hud, float y) {
    at(hud, spr_board).y = y;
    at(hud, spr_board + 1).y = y - 26;
    at(hud, spr_board + 2).y = y;
    at(hud, spr_board + 3).y = 26 + y;
    at(hud, spr_board + 4).y = y;
}

// bbLotTexts' English: who stops the wheel, then what each draw does
constexpr const char* lot_lines[33] = {
    "1P - Press the A Button to stop the wheel!  The", "order of the pockets and the number of the jump",
    "boards change according to the outcome.",
    "2P - Press the A Button to stop the wheel!  The", "order of the pockets and the number of the jump",
    "boards change according to the outcome.",
    "COM stops the wheel.  The order of the pockets", "and the number of the jump boards change",
    "according to the outcome.",
    "Normal Shift:", "A basic shift. You will have three jump boards.", "",
    "Homerun Shift:", "All jump boards appear, but all pockets become Out", "pockets.  You will have all the jump boards.",
    "Right Shift:", "Hit pockets move to the right side.  You will have", "the jump boards on the right.",
    "Left Shift:", "Hit pockets move to the left side.  You will have the", "jump boards on the left.",
    "Hit Shift:", "All pockets become One Base hits.  You will have", "no jump boards.",
    "Center Shift:", "Hit pockets move to the center.  You will have jump", "boards in the center.",
    "Half Out:", "Half of the pockets become Out pockets.  You will", "have two jump boards.",
    "Lucky Seven:", "All pockets become Hit pockets.", "You will have three jump boards.",
};

} // namespace

const char* baseball_lot_line(int line) {
    return line >= 0 && line < 33 ? lot_lines[line] : "";
}

// the scoreboard at the bottom: each side's runs by inning and in all. decomp2: bb_board_show
void board_show(BaseballHud& hud) {
    make_sprites(hud, spr_board, 3);
    at(hud, spr_board).bitmap = bb_scoreboard;
    at(hud, spr_board).depth = 0.2f;
    plate(at(hud, spr_board + 1), hud.player[0]);
    plate(at(hud, spr_board + 2), hud.player[1]);
    int next = spr_board + 3;
    for (int i = 1; i <= 12; ++i) {
        make_sprites(hud, next, 1);
        BaseballSprite& s = at(hud, next++);
        const bool shown = i <= hud.inning_count || runs_at(hud, i, 0) >= 0 ||
                           (runs_at(hud, i - 1, 1) >= 0 && runs_at(hud, 0, 0) == runs_at(hud, 0, 1));
        s.bitmap = shown ? static_cast<std::uint16_t>(i + bb_score_inning_1 - 1) : static_cast<std::uint16_t>(bb_score_inning_hyphen);
    }
    for (int i = 0; i < 2; ++i) {
        for (int j = 0; j < 13; ++j) {
            const int runs = runs_at(hud, j, i);
            if (runs >= 0) {
                make_sprites(hud, next, 1);
                BaseballSprite& ones = at(hud, next++);
                ones.bitmap = static_cast<std::uint16_t>(runs % 10 + bb_score_0);
                if (runs >= 10) {
                    ones.align = 1;
                    make_sprites(hud, next, 1);
                    BaseballSprite& tens = at(hud, next++);
                    tens.bitmap = static_cast<std::uint16_t>(runs / 10 + bb_score_0);
                    tens.align = 7;
                } else if (i == 1 && won_unbatted(hud, j)) {
                    ones.align = 7;
                    make_sprites(hud, next, 1);
                    BaseballSprite& x = at(hud, next++);
                    x.bitmap = bb_score_batsu;
                    x.align = 1;
                    x.scale_x = 0.5f;
                }
            } else if (i == 1 && j >= hud.inning_count && runs_at(hud, j, 0) >= 0 &&
                       runs_at(hud, 0, 1) > runs_at(hud, 0, 0)) {
                make_sprites(hud, next, 1);
                at(hud, next++).bitmap = bb_score_batsu;
            }
        }
    }
    board_move(hud, 320, 360);
}

// decomp2: board_hide_draw
bool board_hide_main(BaseballHud& hud) {
    const float t = static_cast<float>(32 - hud.timer);
    board_move(hud, 320, 360 + 0.21875f * (t * t));
    if (hud.timer == 0) {
        free_sprites(hud, spr_board, 67);
        return false;
    }
    return true;
}

// the stadium's name drops in, VS grows, each side's board slides in from its edge. decomp2: title_show
void title_show(BaseballHud& hud) {
    static constexpr std::uint16_t teams[4] = {bb_title_aiai, bb_title_meemee, bb_title_baby, bb_title_gongon};
    make_sprites(hud, spr_board, 9);
    int n = spr_board;
    for (int i = 0; i < 2; ++i) {
        BaseballSprite& s = at(hud, n++);
        s.bitmap = bb_banana_stadium; // ours has the banana stadium only
        place(s, 320, -256);
    }
    BaseballSprite& vs = at(hud, n++);
    vs.bitmap = bb_title_vs;
    place(vs, 320, 284);
    vs.scale_x = vs.scale_y = 0;
    for (int i = 0; i < 2; ++i) {
        BaseballSprite& board = at(hud, n++);
        board.bitmap = bb_title_name_board;
        board.depth = 0.2f;
        place(board, -256, 424);
        BaseballSprite& who = at(hud, n++);
        plate(who, hud.player[static_cast<std::size_t>(i)]);
        place(who, -256, 424);
        BaseballSprite& team = at(hud, n++);
        team.bitmap = teams[hud.team[static_cast<std::size_t>(i)] & 3];
        place(team, -256, 424);
    }
    hud.timer = 32;
}

// decomp2: title_draw
bool title_main(BaseballHud& hud) {
    title_move(hud, sq(static_cast<float>(hud.timer)) / 1024);
    return hud.timer > 0;
}

// decomp2: title_hide_draw
bool title_hide_main(BaseballHud& hud) {
    title_move(hud, sq(static_cast<float>(32 - hud.timer)) / 1024);
    if (hud.timer == 0) {
        free_sprites(hud, spr_board, 9);
        return false;
    }
    return true;
}

// the field and who is on it: 6.44 of the screen's units to one of the world's, at full size. decomp2: bb_map_move
void map_move(BaseballHud& hud) {
    BaseballSprite& field = at(hud, spr_map);
    if (!field.bitmap) {
        return;
    }
    const float x = field.x, y = field.y, scale = field.scale_x;
    constexpr float k = 6.4444447f;
    field.wide_x = x;
    const auto spot = [&](BaseballSprite& s, BaseballMapSpot p) {
        s.x = x + k * p.x * scale;
        s.y = y + (108 + k * p.z) * scale;
        s.scale_x = s.scale_y = scale;
        s.wide_x = x;
    };
    int n = spr_map + 1;
    spot(at(hud, n++), hud.ball);
    for (int i = 0; i < 7; ++i) {
        spot(at(hud, n++), hud.fielders[static_cast<std::size_t>(i)]);
    }
    for (int i = 0; i < 4; ++i) {
        BaseballSprite& s = at(hud, n++);
        if (i < hud.runner_count) {
            spot(s, hud.runners[static_cast<std::size_t>(i)]);
        } else {
            s.y = -256;
            s.wide_x = x;
        }
    }
}

// small at the top right, or large in the middle. decomp2: map_show
void map_show(BaseballHud& hud) {
    make_sprites(hud, spr_map, 13);
    BaseballSprite& field = at(hud, spr_map);
    field.bitmap = bb_map;
    field.depth = 0.2f;
    if (hud.call == 0x34 || hud.call == 0x37) {
        place(field, 320, 240);
    } else {
        place(field, 540, 80);
        field.scale_x = field.scale_y = 0.5f;
    }
    at(hud, spr_map + 1).bitmap = bb_map_icon_yellow;
    for (int i = 0; i < 7; ++i) {
        at(hud, spr_map + 2 + i).bitmap = bb_map_icon_blue;
    }
    for (int i = 0; i < 4; ++i) {
        at(hud, spr_map + 9 + i).bitmap = bb_map_icon_red;
    }
    map_move(hud);
}

// the map grows to the middle (0x36) or goes back (0x37). decomp2: map_zoom_draw
bool map_zoom_main(BaseballHud& hud) {
    const float timer = static_cast<float>(hud.timer);
    const float t = hud.call == 0x36 ? sq(16 - timer) / 256 : sq(timer) / 256;
    BaseballSprite& field = at(hud, spr_map);
    place(field, 540 - 220 * t, 80 + 160 * t);
    field.scale_x = field.scale_y = 0.5f + 0.5f * t;
    map_move(hud);
    return hud.timer > 0;
}

// the draw's three lines, and its picture at the left for a result. decomp2: lot_set_text
void lot_set_text(BaseballHud& hud, int text) {
    static constexpr std::uint16_t pictures[7] = {bb_lot_h, bb_lot_r, bb_lot_l, bb_lot_1, bb_lot_c, bb_lot_out, bb_lot_7};
    for (int i = 0; i < 3; ++i) {
        BaseballSprite& s = at(hud, spr_board + 1 + i);
        s.line = static_cast<std::int8_t>(i + text * 3);
        s.x = text < 4 ? 320 : 144;
    }
    BaseballSprite& picture = at(hud, spr_board + 4);
    if (text >= 4) {
        picture.bitmap = pictures[text - 4];
        picture.x = 96;
        picture.opacity = 1;
    } else {
        picture.x = 1000;
        picture.opacity = 0; // no picture: the original's sprite has none
    }
}

// the panel rises from the bottom. decomp2: lot_show, lot_draw
void lot_show(BaseballHud& hud) {
    make_sprites(hud, spr_board, 5);
    BaseballSprite& panel = at(hud, spr_board);
    panel.bitmap = bb_lot_panel;
    panel.depth = 0.2f;
    place(panel, 320, 640);
    for (int i = 0; i < 3; ++i) {
        BaseballSprite& s = at(hud, spr_board + 1 + i);
        s.align = 1; // a text sprite: drawn as its line
        s.scale_x = 0.68f;
        s.scale_y = 0.8f;
        place(s, 144, 640);
    }
    at(hud, spr_board + 4).y = 640;
    lot_set_text(hud, hud.lot_text);
    hud.timer = 16;
}

bool lot_main(BaseballHud& hud) {
    lot_move(hud, 416 + 0.5f * sq(static_cast<float>(hud.timer)));
    return hud.timer > 0;
}

// decomp2: lot_hide_draw
bool lot_hide_main(BaseballHud& hud) {
    lot_move(hud, 416 + 0.5f * sq(static_cast<float>(16 - hud.timer)));
    if (hud.timer == 0) {
        free_sprites(hud, spr_board, 5);
        return false;
    }
    return true;
}
