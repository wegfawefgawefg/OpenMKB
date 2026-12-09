#pragma once
// Monkey Dogfight's screen: the score, the clock, life, missiles, speed, altimeter, radar, the
// warnings, the results; in one to four views over the whole screen.
#include "screens/bitmaps.hpp"
#include "screens/draw.hpp"
#include "world/world.hpp"

#include <span>

// bmp_dog2.tpl's pictures, by the names' order (decomp2: bmpDog2Names; 0x1200 on in the original)
enum DogBitmap : int {
    dog2_altimeter = 0x00,
    dog2_alt_bar = 0x02,
    dog2_alt_capsule_blue = 0x03, dog2_alt_capsule_green, dog2_alt_capsule_red, dog2_alt_capsule_yellow,
    dog2_missile_icon = 0x08,
    dog2_speed_unit = 0x14, // "dog_kmh"; the American disc's number is miles an hour
    dog2_alt_arrow_blue = 0x15,
    dog2_life = 0x16, dog2_life_s, dog2_life_frame, dog2_life_frame_s,
    dog2_score_word = 0x1A, // "dog_mainscore_moji"
    dog2_star = 0x1C,       // a round won
    dog2_player = 0x1E,     // faces: 1P to 4P and the computer across, by ball colour down
    dog2_radar = 0x21,
    dog2_alert_lock = 0x23,
    dog2_live = 0x25,
    dog2_result_frame = 0x28, dog2_result_blue, dog2_result_green, dog2_result_red, dog2_result_yellow,
    dog2_time_frame = 0x33,
    dog2_live_shine = 0x35,
    dog2_alt_arrow_green = 0x37, dog2_alt_arrow_red, dog2_alt_arrow_yellow,
    dog2_alert_missile = 0x3A,
    dog2_life_m = 0x3B, dog2_life_frame_m, // three or four views'
};

inline Bitmap dog2(DogBitmap index) {
    return static_cast<Bitmap>((bank_dog2 << 8) + index);
}

// game 2's common "frame": the lines between the views
inline constexpr Bitmap separator_bitmap = static_cast<Bitmap>((bank_com2 << 8) + 0x4C);

// one view on this screen: its part of the window (Scene::rect), whom it follows, the seat at it
struct DogfightPane {
    float rect[4];
    int player;
    int seat;
};

// the whole screen's: each view's HUD by its edges, the clock and the list of planes no view here
// follows once, the lines between the views; `alpha` of the way to the next step from `last`;
// `zoom` the HUD's UI scale; `models`: m_dog2.gma's first (the radar's blips), or -1
void draw_dogfight_hud(Canvas& canvas, const World& last, const World& world, std::span<const DogfightPane> views,
                       float alpha, float zoom, ModelId models);

// dogfight_split.cpp: decomp2's dogfightViewLayout for these views: 0 one, 1 two over each other,
// 2 three with one wide, 3 quarters, 4 two side by side
int dogfight_layout(std::span<const DogfightPane> views);
// a view's edge on the 640x480 screen: x 0 left, 1 right, 4 middle; y 2 top, 3 bottom, 4 middle
float dogfight_view_x(const DogfightPane& view, int anchor);
float dogfight_view_y(const DogfightPane& view, int anchor);
// what is drawn next keeps to x, y of the screen: on a wide window as far across, the UI scale
// growing about it (with Zoom::own)
void dogfight_pin(Canvas& canvas, float x, float y);
void dogfight_unpin(Canvas& canvas);
void draw_dogfight_separators(Canvas& canvas, int layout, std::span<const DogfightPane> views);
// three views: the LIVE logo in the empty quarter
void draw_dogfight_live_logo(Canvas& canvas, float zoom);
// the last five seconds, big, once in the screen's middle
void draw_dogfight_countdown(Canvas& canvas, const World& world, int views, float alpha, float zoom);
// READY, GO, TIME UP, WIN, LOSE and the like over a view, `steps` into the phase
void draw_dogfight_words(Canvas& canvas, const World& world, const DogfightPane& view, int layout, float steps);
// a cell of the face sheet (dog2_player) for a player, its top left at x, y
void draw_dogfight_face(Canvas& canvas, const World& world, int player, float x, float y, float zoom_x,
                        float zoom_y, float alpha);
// dogfight_results.cpp: everyone's card, `steps` into the results
void draw_dogfight_results(Canvas& canvas, const World& world, float steps);
// when the results pick the winners (dogfight_round_over): Survival's at once, the clock's as the panel
// has gone, 5 s in
float dogfight_winners_at(const World& world);
// a plane's round, once they're picked: 0 lost, 1 won, 2 drawn (more than one won)
int dogfight_round(const World& world, int player);
