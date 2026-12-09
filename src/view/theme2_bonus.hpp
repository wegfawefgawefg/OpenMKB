#pragma once
// Game 2's bonus stages: day and night from the sky's turn, the star lights' flares, the glass
// bending what is behind it, the clouds drawn after the rest. Only for show. decomp2: bg_bns2.c
#include "render/frame.hpp"
#include "view/stage_view.hpp"
#include "view/theme2_lava.hpp"

#include <array>

inline constexpr int bonus_theme = 26;

// a background (or foreground) object, by its list and place in it
struct BonusObject {
    bool foreground = false;
    std::uint16_t index = 0;
};

// decomp2: BGBns2Star
struct BonusStar {
    BonusObject at;
    ModelId model = -1;
    float radius = 0;         // its model's, times its x size
    float offsets[2][2] = {}; // the two depth probes', x and y in the camera's space round its middle
    bool shown = false, last_shown = false;
    Mtx place, last_place; // its pose (before the background's own turn), now and a step ago
    float translucency = 0, last_translucency = 0;
};

// each viewer's look at the stars: how much of each probe was seen, now and a step ago
struct BonusStarEyes {
    float bright[32][2] = {}, last_bright[32][2] = {};
};

struct BonusView {
    bool still = false; // its clock stands (the world paused, not in View stage): so does the sky
    std::uint32_t tick = 0;
    int steps = 0;
    // decomp2: BGBns2Sky. Our light ways are the way it shines, the original's turned round
    bool has_sky = false;
    BonusObject sky;
    Vec3 sun_start, axis; // the original's: the sun at turn 0, and what it turns about
    Vec3 sun_way, last_sun_way;
    Colour sun, last_sun;       // light 4, the background's
    Colour stage, last_stage;   // light 1, the stage's first
    Vec3 ambient, last_ambient, ambient_speed; // the background's
    int star_count = 0;
    std::array<BonusStar, 32> stars;
    std::array<BonusStarEyes, stage2_viewers> eyes;
    int glass_count = 0, cloud_count = 0;
    std::array<BonusObject, 16> glasses;
    std::array<BonusObject, 6> clouds;
    TextureId glass_bend = no_texture, glass_shine = no_texture; // common.gma 97 and 95's
};

// decomp2: bg_bns2_init, bns2_obj_find_proc, bns2_sky_init, bns2_stars_init. `sun` and `stage` are the
// lights it starts from
void start_bonus(BonusView& bonus, const StageView& base, const Stage& stage, const Light& sun,
                 const Light& stage_light);
// after every world step. decomp2: bns2_sky_tick
void step_bonus(BonusView& bonus, const Stage& stage, std::uint32_t clock);
// each viewer's stars, from the depth probes draw_bonus_air asked for (none: on the screen is seen).
// decomp2: bns2_flares_draw's first half
void step_bonus_eyes(BonusView& bonus, int viewer, const Mtx& camera, float aspect, const ProbeAnswers* probes);
// the lights between steps: the stage's first light, the background's sun and its ambient
void light_bonus(const BonusView& bonus, float part, Light& stage_light, Light& sun, Colour& ambient);
// false if the base doesn't draw this one (glass and clouds); a star draws writing no depth.
// decomp2: bns2_stars_draw, bns2_clouds_hide
bool draw_bonus_object(const BonusView& bonus, bool foreground, std::size_t index, ModelDraw& draw);
// the glass, bending the screen behind it, and the clouds, after the other background objects.
// decomp2: bns2_glass_draw, bns2_clouds_draw
void draw_bonus_things(const BonusView& bonus, const StageView& base, const Stage& stage, const Mtx& untilt,
                       float seconds, Scene& scene);
// the stars' flares over everything, and the probes for the next steps. decomp2: bns2_flares_draw
void draw_bonus_air(const BonusView& bonus, int viewer, float aspect, const Mtx& untilt, float part, Scene& scene);
