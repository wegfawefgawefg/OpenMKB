#pragma once
// Monkey Shot's enemies, bullets, falling things and items, from the course's own models (init/m_gun2_N.gma).
// decomp2: shooting_disp.c, shooting_item.c
#include "disc/disc.hpp"
#include "render/frame.hpp"
#include "view/sets_ahead.hpp"
#include "view/ape2.hpp"
#include "world/shot_skeleton.hpp"
#include "world/world.hpp"

#include <array>
#include <vector>

struct Renderer;
struct Ball2Models;

inline constexpr int max_shot_pieces = 16;

struct ShotModels {
    ModelId body = -1;
    ModelId bullet = -1;
    std::array<ModelId, 4> parts{-1, -1, -1, -1};
    std::array<ModelId, max_shot_pieces> pieces{};
};

// shooting_effect.c's effects: the view's own, from the world's cues (decomp2: SH_EFFECT_*)
enum class ShotFxKind : std::uint8_t { hit, puff, spark, boss_spark, score, score2, sight, wave, ray, gather, shock };
struct ShotFx {
    ShotFxKind kind = ShotFxKind::hit;
    bool big = false;   // a hit on a target, not on a bullet; a score doubled
    bool near = false;  // a spark coming at the camera: drawn from its head back
    int timer = 0;      // steps left
    int spin = 0;
    int player = 0;
    int points = 0;
    Vec3 pos{};
    Vec3 vel{};         // sparks: their move; scores, the wave: their place on the screen (x, y up, depth)
    Vec3 trail[3]{};    // a spark's last three places; a ray's two far corners
};

struct ShotView {
    int course = -1; // whose models are loaded
    ModelId first = -1; // the course's models by number (decomp2: MODEL(id))
    int model_count = 0;
    std::array<BossMotion, max_shot_targets> doms{}; // each DOM's motion on dom.skl
    std::array<std::uint8_t, max_shot_targets> dom_on{};
    std::array<ShotModels, shot_kinds> kinds{};
    std::array<ModelId, 7> items{};
    ModelId shot = -1;
    ModelId gun = -1; // in the results' hands
    std::vector<ShotFx> fx;
    std::uint32_t fx_seed = 1;
    std::array<int, max_players> shown_score{}; // the HUD's: the pop-ups' points added as they land
    int score_depth = 0;       // the next score's depth, so they don't cut each other (shScoreDepth)
    Vec3 last_eye{};           // the ride's camera a step before: sparks move with it
    int last_shake = 0;
    int shake_timer = 0;       // the camera's shake. decomp2: sh_boss_shake, camera_shake_main
    Vec3 shake{}, shake_last{}, shake_vel{};
    // the results' apes (shot_apes.cpp)
    std::array<ApeCharacter, 4> ape_files;
    std::array<Ape, max_players> apes;
    ShotPhase ape_phase = ShotPhase::intro;
    int ape_steps = 0;
    std::uint32_t ape_luck = 1;
};

// the course's models, when the course changes
// starts reading its files (`course`'s, and the gunners' apes) while its stage comes in
void read_shot_ahead(const ShotView& view, SetsAhead& ahead, const Disc& disc2, int course);
void read_shot_apes_ahead(const ShotView& view, SetsAhead& ahead, const Disc& disc2, const World& world);
void load_shot_view(ShotView& view, SetsAhead& ahead, const Disc& disc2, Renderer& renderer, int course);
struct ShotData;
void draw_shot_world(const ShotView& view, const ShotData& data, const Ball2Models& balls, const World& last,
                     const World& world, float part, Scene& scene);
// shot_boss_view.cpp: the DOMs' motions, once a world step
void step_shot_view(ShotView& view, const ShotData& data, const World& world);
void draw_shot_dom(const ShotView& view, const ShotData& data, const World& world, std::size_t index, const Mtx& place,
                   Colour flash, Scene& scene);
void draw_shot_boss(const ShotView& view, const ShotData& data, const World& world, Scene& scene);
// shot_effects.cpp: the effects, from this step's cues
void step_shot_effects(ShotView& view, const World& world);
void draw_shot_effects(const ShotView& view, const World& world, float part, Scene& scene);
// shot_apes.cpp: the results' apes with their guns
void load_shot_apes(ShotView& view, SetsAhead& ahead, const Disc& disc2, Renderer& renderer, const World& world);
void step_shot_apes(ShotView& view, const World& world);
struct Ball2Models;
void draw_shot_apes(const ShotView& view, const Ball2Models& balls, const World& last, const World& world, float part,
                    Scene& scene);
// the boss's shake, moving the whole picture
Vec3 shot_shake(const ShotView& view, float part);
// shot_effects_screen.cpp: the score pop-ups, sight rings and the wave flash, drawn in the camera's space
void draw_shot_screen_effects(const ShotView& view, const World& world, float part, Scene& scene);
void draw_boss_shots(const ShotView& view, const World& world, Scene& scene);
bool shot_screen_copied(const MonkeyShot& shot);
void add_shot_screen_copy(Scene& scene);
