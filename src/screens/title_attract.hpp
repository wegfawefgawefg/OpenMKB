#pragma once
// The attract loop after the title has stood, and the boot's logo (title_attract.cpp).
#include "records.hpp"
#include "screens/pages.hpp"

struct Cutscene;
struct ScreenFade;

bool title_stood(int idle);                // the title has stood its 1200 steps
struct Audio;
struct GameData;
struct StageThings;
struct View;

void start_title_attract(TitleAttract& attract, AttractPart part, ScreenFade& fade, GameData& data);
// one step; `start`: Start was pressed. False once the loop is back at the title
bool step_title_attract(TitleAttract& attract, ScreenFade& fade, Audio& audio, bool start, GameData& data,
                        View& view, const Cutscene& cutscene);
// game 2's movie: the story chapter the cutscene player is to play now (-1 none), and the scene it starts at
// Start over game 2's movie or demo: true if it fades out by itself first (the movie over 30,
// the demo over 60 before beat 96). decomp2: adv_movie_main, adv_demo_tick_function
bool leave_title_attract(TitleAttract& attract, ScreenFade& fade);
// Start over the how-to, a replay or the rankings: their words, tables and banners go, and no more come.
// decomp: adv_skip_to_title, submode_adv_ranking_main_func's ranking_screen_close(0), replay_banner_close(0)
void close_title_attract(TitleAttract& attract);
int attract_movie(const TitleAttract& attract, int& first_scene);
// the attract's replay, when the view is showing it rather than the party's world
const World* attract_world(const TitleAttract& attract);
void draw_title_attract(Canvas& canvas, TitleAttract& attract, const Records& records, const StageThings& things,
                        float alpha);
