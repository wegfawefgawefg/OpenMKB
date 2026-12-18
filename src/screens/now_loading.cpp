#include "screens/now_loading.hpp"

#include "math/trig.hpp"
#include "render/sprite_frame.hpp"
#include "screens/bitmaps.hpp"
#include "screens/fade.hpp"
#include "screens/draw.hpp"
#include "screens/text.hpp"
#include "world/course2.hpp"
#include "world/world.hpp"

#include <cmath>
#include <string_view>

static constexpr float letter_scale = 0.375f, cell = 72 * letter_scale;
static constexpr float line_y = 456, gone_y = 544, right_pivot = 0x220;
static constexpr int wave_steps = 180;

// the pictures a letter can turn into on odd rounds: game 2's com bank's monkey faces
static constexpr int faces[16] = {0x31, 0x48, 0x5D, 0x41, 0x0A, 0x14, 0x24, 0x36,
                                  0x31, 0x48, 0x5D, 0x41, 0x4D, 0x17, 0x27, 0x39};

// the original's rand(): 0 to 0x7FFF
static int next_random(NowLoading& loading) {
    loading.random = loading.random * 1103515245u + 12345u;
    return static_cast<int>(loading.random >> 16 & 0x7FFF);
}

static float random_part(NowLoading& loading) {
    return static_cast<float>(next_random(loading)) / 32767.0f;
}

// decomp2: g_draw_now_loading_text, fn_2_EB6C
void start_now_loading(NowLoading& loading, LoadingWay way, std::uint32_t seed) {
    loading = {};
    loading.way = way;
    loading.random = seed | 1;
    loading.hopping = true;
    loading.round = -1; // fn_2_EB6C's memset: the first wave turns letters into faces
    loading.next_hop = wave_steps;
    static constexpr std::string_view text = "NOW LOADING";
    float x = 616 - cell * static_cast<float>(text.size());
    std::size_t n = 0;
    for (const char c : text) {
        if (c != ' ' && n < loading.letters.size()) {
            LoadingLetter& letter = loading.letters[n];
            letter.letter = c;
            letter.on = true;
            letter.phase = static_cast<float>(n << 15);
            letter.x = x;
            letter.floor_y = letter.y = letter.last_y = line_y;
            letter.vy = -20 * random_part(loading);
            letter.bob = letter_scale;
            ++n;
        }
        x += cell;
    }
}

// decomp2: fn_2_EA58
void end_now_loading(NowLoading& loading) {
    if (!loading.hopping) {
        return;
    }
    loading.hopping = false;
    for (LoadingLetter& letter : loading.letters) {
        if (letter.on && std::fabs(letter.vy) < 1) {
            letter.vy += -20 * random_part(loading);
            letter.phase += (next_random(loading) & 1) != 0 ? 65536.0f : -65536.0f;
        }
    }
}

void clear_now_loading(NowLoading& loading) {
    loading = {};
}

// decomp2: fn_2_EBBC: the first letter's sprite hops the next in turn, then each moves
static void step_once(NowLoading& loading) {
    if (loading.hopping) {
        if (loading.next_hop < static_cast<int>(loading.letters.size())) {
            LoadingLetter& letter = loading.letters[static_cast<std::size_t>(loading.next_hop)];
            if (letter.on) {
                letter.phase += 65536.0f * static_cast<float>(1 << (next_random(loading) & 3));
                letter.vy += -10 * (1 + random_part(loading));
                letter.next_face = (loading.round & 1) != 0 ? faces[next_random(loading) % 16] : -1;
            }
        }
        if (--loading.next_hop < 0) {
            ++loading.round;
            loading.next_hop = wave_steps;
        }
    }
    bool any = false;
    for (LoadingLetter& letter : loading.letters) {
        if (!letter.on) {
            continue;
        }
        letter.phase *= 0.97f;
        const auto angle = static_cast<std::uint16_t>(static_cast<int>(letter.phase));
        const float bob = letter_scale * sine(static_cast<std::int16_t>(angle + 0x4000));
        if (letter.next_face != -2 && letter.bob * bob < 0) {
            letter.face = letter.next_face;
            letter.next_face = -2;
        }
        letter.bob = bob;
        letter.vy += 0.48f;
        letter.vy *= 0.98f;
        letter.last_y = letter.y;
        letter.y += letter.vy;
        if (loading.hopping) {
            if (letter.y > letter.floor_y) {
                letter.y = letter.floor_y;
                if (letter.vy > 0) {
                    if (letter.vy > 8) {
                        letter.phase += (next_random(loading) & 1) != 0 ? 65536.0f : -65536.0f;
                    }
                    letter.vy *= -(0.6f + 0.3f * random_part(loading));
                }
            }
        } else if (letter.y > gone_y) {
            letter.on = false;
        }
        any = any || letter.on;
    }
    if (!any) {
        loading.way = LoadingWay::none;
    }
}

void step_now_loading(NowLoading& loading, int steps) {
    for (int i = 0; i < steps && loading.way != LoadingWay::none; ++i) {
        step_once(loading);
    }
}

void draw_now_loading(const NowLoading& loading, Canvas& canvas) {
    if (loading.way == LoadingWay::none) {
        return;
    }
    const float anchor = canvas.anchor;
    canvas.anchor = pivot_anchor(right_pivot);
    for (const LoadingLetter& letter : loading.letters) {
        if (!letter.on) {
            continue;
        }
        Look look;
        look.x = letter.x;
        look.y = letter.last_y + (letter.y - letter.last_y) * canvas.part;
        look.align = Align::centre_bottom;
        if (letter.face >= 0) {
            look.scale_x = std::fabs(letter.bob) * 0.84375f;
            look.scale_y = letter_scale * 0.5484375f;
            draw_bitmap(canvas, static_cast<Bitmap>((bank_com2 << 8) + letter.face), look);
            continue;
        }
        // a glint as it turns: (192, 192, 224) x sin(angle + 0x7800) to the 4th
        const auto angle = static_cast<std::uint16_t>(static_cast<int>(letter.phase));
        float shine = sine(static_cast<std::int16_t>(angle + 0x7800));
        shine = shine * shine * shine * shine;
        look.add = {192 / 255.0f * shine, 192 / 255.0f * shine, 224 / 255.0f * shine, 0};
        look.scale_x = std::fabs(letter.bob);
        look.scale_y = letter_scale;
        draw_text(canvas, Font::asc2_72x64, std::string_view(&letter.letter, 1), look);
    }
    canvas.anchor = anchor;
}

void follow_now_loading(NowLoading& loading, const ScreenFade& fade, const World& seen, bool scene_done,
                        std::uint32_t seed) {
    const bool black = fade.kind == FadeKind::out || fade.kind == FadeKind::hold;
    const bool to_scene = seen.screen == Screen::stage && seen.end == StageEnd::goal_replay &&
                          seen.run.course == Course::story && story_stage_ends_world(seen);
    // Story from the menus, a new story: its opening scene. decomp2: dmd_scen_newgame_main
    bool none_done = true, all_done = true;
    for (const std::uint16_t done : seen.story_done) {
        none_done = none_done && done == 0;
        all_done = all_done && done == story_world_done;
    }
    const bool opening = seen.screen == Screen::menu && seen.menu.page == MenuPage::main &&
                         seen.menu.cursor == main_story && seen.menu.accept_steps > 0 &&
                         (all_done || (none_done && seen.story_tally.steps == 0));
    if (loading.way == LoadingWay::none && black && (to_scene || opening)) {
        start_now_loading(loading, LoadingWay::into_scene, seed);
    }
    if (loading.way == LoadingWay::into_scene && seen.screen == Screen::cutscene) {
        clear_now_loading(loading);
    }
    if (scene_done && !is_ending_cutscene(seen.cutscene)) {
        start_now_loading(loading, LoadingWay::out_of_scene, seed);
    }
    if (loading.way == LoadingWay::out_of_scene && (fade.kind == FadeKind::in || fade.kind == FadeKind::none) &&
        seen.screen != Screen::cutscene) {
        end_now_loading(loading);
    }
}
