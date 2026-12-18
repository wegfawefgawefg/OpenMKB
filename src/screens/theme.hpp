#pragma once
// Whose look the menus have. The shared pages (the title, the first menu, the courses and party
// games of both, the party, the monkey, the options) are both games': game 1's garden and game 2's
// jungle stage take turns behind them, and so do their menu songs. Where the cursor is on one
// game's course or party game, the backdrop swoops over to that game's and its song crosses in.
// What was picked from them has its own game's backdrop, wood, cursor and song, and so do the
// pages over its game.
#include "screens/draw.hpp"
#include "world/world.hpp"

struct State;
struct Audio;

enum class Theme : std::uint8_t { both, one, two };

// what this machine's menu backdrop is doing: how much of game 2's stage shows, eased toward where
// it is going, so a cursor flicking between the games is followed from wherever it is
struct Backdrop {
    float two = 0, speed = 0;         // game 2's share, 0 to 1, and how fast it moves a second
    float swoop = 0, swoop_speed = 0; // 1 swooping with the cursor or a pick, 0 fading in turns
    bool to_two = false;              // where it is going
    float since = 0;                  // seconds since it turned
};

// how stiff the backdrop's spring is following the cursor: most of the way in about 0.6 s
inline constexpr float quick_stiffness = 8;
// a critically damped spring toward target (theme.cpp)
void spring(float& at, float& speed, float target, float stiffness, float seconds);

Theme menu_theme(const World& world);
// of what is behind this machine's pages, or the menus when none are up
Theme front_theme(const State& state);
// the game of the item under the cursor on the shared pages that list both: both for none
Theme hovered_theme(const State& state);
// every frame the menus may show
void step_backdrop(Backdrop& backdrop, Theme theme, Theme hovered, float seconds);
// how far game 2's stage camera is swung off its shot, 0 to 1
float backdrop_away(const Backdrop& backdrop);
// game 1's half of the backdrop over game 2's stage (which main.cpp has the view draw first)
inline constexpr float menu_backdrop_zoom = 1.06f;
void draw_menu_backdrop(Canvas& canvas, const Backdrop& backdrop, float seconds, Bitmap picture = bmp_sel_bg_sel,
                        float zoom = menu_backdrop_zoom);
// the menus' song, following the backdrop; `title`: the title's
// `party2`: game 2's party game chosen (party2_chosen), -1 none
// the title's song, in both looks (game 2's 0x36)
inline constexpr int title_track2 = 54;
void play_theme_music(Audio& audio, const Backdrop& backdrop, bool story, bool title = false, int party2 = -1);
// the game 2 party game whose page is up or whose row was just taken: its place in game 2's list
// (Race, Fight, Target, Billiards, Bowling, Golf, Boat, Shot, Dogfight, Soccer, Baseball, Tennis), else -1
int party2_chosen(const World& world);
// the stage behind game 2's menus for where they are (view/menu_stage.hpp)
int menu_stage_wanted(const World& world);
