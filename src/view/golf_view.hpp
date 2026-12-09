#pragma once
// Monkey Golf's own 3D: the hole seen from above in the top right corner.
#include "disc/disc.hpp"
#include "render/frame.hpp"
#include "render/renderer.hpp"
#include "view/sets_ahead.hpp"
#include "view/stage_view.hpp"
#include "world/world.hpp"

inline constexpr int golf_club_model = 0; // of init/m_golf.gma

// where the club is from the hand while this ball's golfer swings; false when there is none
bool golf_club_at(const World& world, int ball, Mtx& at);

// starts reading game 2's clubs while the hole comes in
void read_golf_models2_ahead(SetsAhead& ahead, const Disc& disc2);
// game 2's init/m_golf.gma (the club, the flags), once; -2 when it isn't there
ModelId load_golf_models2(SetsAhead& ahead, const Disc& disc2, Renderer& renderer);

// the hole's flag in the cup, turned to the camera. `models`: that game's init/m_golf.gma
void draw_golf_flag(const World& world, int player, ModelId models, Scene& scene);

// game 2's shot preview: where a full shot as aimed flies
void draw_golf_path(const World& world, const Stage& stage, int player, ModelId dot, Scene& scene);

// the map over `under`, a player's view, while they play; `aspect` is the window's
void draw_golf_map(const StageView& stage_view, const Stage& stage, const World& last,
                   const World& world, float part, float aspect, float zoom, const Scene& under,
                   Scene& map);
