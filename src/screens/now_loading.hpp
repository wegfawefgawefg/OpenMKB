#pragma once
// Game 2's NOW LOADING: a letter each, hopping in a wave and spinning, some turning into monkey faces
// edge on; once what it waited for is up they hop once more and fall off the bottom. Story shows it
// on the way into a scene and back from one (scen_mode.c dmd_scen_sceneplay_init, dmd_scen_scnplay_return).
// Ours has no loading: it plays over the fades that are already there and holds nothing up.
// decomp2: scen_disp.c g_draw_now_loading_text, fn_2_EA58, fn_2_EBBC
#include <array>
#include <cstdint>

struct Canvas;

struct LoadingLetter {
    char letter = 0;
    float phase = 0; // of its spin, 0x10000 a turn
    float x = 0, floor_y = 0, y = 0, last_y = 0, vy = 0;
    float bob = 0; // its width now: the spin's cosine
    int face = -1;      // drawn as this picture of game 2's com bank in its place
    int next_face = -2; // taken when it turns edge on; -2 none
    bool on = false;
};

enum class LoadingWay : std::uint8_t { none, into_scene, out_of_scene };

struct NowLoading {
    LoadingWay way = LoadingWay::none;
    bool hopping = false;
    int round = 0;
    int next_hop = 0;
    std::uint32_t random = 1;
    std::array<LoadingLetter, 10> letters{};
};

void start_now_loading(NowLoading& loading, LoadingWay way, std::uint32_t seed);
// what it waited for is up: the letters hop once and fall off. decomp2: fn_2_EA58
void end_now_loading(NowLoading& loading);
// at once, as the original's sprites go with a new mode
void clear_now_loading(NowLoading& loading);
void step_now_loading(NowLoading& loading, int steps);
// over the screen's fade, as the original's sprites are
void draw_now_loading(const NowLoading& loading, Canvas& canvas);

struct World;
struct ScreenFade;
// Story's: on with the black before a world's scene (as dmd_scen_sceneplay_init's), gone when the scene
// starts; on again when a Story scene is done (dmd_scen_scnplay_return), falling off as what follows
// comes in (dmd_scen_scnplay_return_loading). `scene_done`: this frame's scene just ended
void follow_now_loading(NowLoading& loading, const ScreenFade& fade, const World& seen, bool scene_done,
                        std::uint32_t seed);
