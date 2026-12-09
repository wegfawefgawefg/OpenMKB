#pragma once
// Monkey Dogfight's own things: the open balls, the missiles and bullets, the items.
#include "disc/disc.hpp"
#include "render/frame.hpp"
#include "view/sets_ahead.hpp"
#include "world/world.hpp"

struct Renderer;
struct TargetView;

// in m_dog2.gma
inline constexpr int dogfight_bunch_model = 1;     // BANANA_10_A
inline constexpr int dogfight_missile_model = 121; // PINE_MISSILE_H
inline constexpr int dogfight_trail_points = 80;   // decomp2: dogfightTrailLen with one view

enum class DogfightFxKind : std::uint8_t { blast, smoke, streak, orbit, fly };

// one effect. decomp2: struct Effect as dogfight_effect.c uses it
struct DogfightFx {
    DogfightFxKind kind;
    int player = -1;
    int timer = 0, length = 0, age = 0;
    Vec3 pos{}, prev{}, vel{}, offset{};
    Vec3 prev_cam{}; // a streak: where it was a step ago, in that step's camera space
    float scale = 1, scale_y = 1, target_scale = 1;
    Colour colour = {1, 1, 1, 1};
    int yaw = 0, spin = 0, spin_to = 0, roll = 0;
    bool missiles = false;     // an item: the missiles' model, flying to the top middle
    bool camera_space = false; // a flying item: pos is in its player's camera space
};

// a missile's smoke trail, newest point first. decomp2: DogfightMissile trail, trailS
struct DogfightTrail {
    std::array<Vec3, dogfight_trail_points> points{};
    std::array<std::int16_t, dogfight_trail_points> s{};
    int count = 0, wait = 0, age = 0;
    std::int16_t next = 0;
};

// the fourth quarter's live feed with three views in quarters: one plane at a time from one of five
// shots, another every 8 to 11 seconds, blended over 1.5. decomp2: dogfight_camera_flyover
struct DogfightFlyover {
    PlayCamera last{}, now{};
    int timer = 0, ball = -1, next = -1, blend = 0;
    std::array<std::uint8_t, max_players> paths{};
    std::uint32_t seed = 1;
};

struct DogfightView {
    bool loaded = false; // or tried to
    ModelId first = -1;  // m_dog2.gma's model 0
    TextureId trail_texture = no_texture;
    float bunch_radius = 0, missile_radius = 0;
    std::vector<DogfightFx> fx;
    std::array<DogfightTrail, max_dogfight_shots> trails{};
    std::array<int, max_players> smoke_wait{};
    std::uint32_t seed = 1;
    DogfightFlyover flyover;
};

// a step of the live feed's camera
void step_dogfight_flyover(DogfightFlyover& fly, const World& world);

// starts reading its files while its stage comes in
void read_dogfight_ahead(const DogfightView& view, SetsAhead& ahead, const Disc& disc2);
void load_dogfight_view(DogfightView& view, SetsAhead& ahead, const Disc& disc, Renderer& renderer);
// as `player` sees it, `part` of the way from the last step to this one; `screens` the views at this
// machine (Monkeys::screens)
void draw_dogfight(const DogfightView& view, const TargetView& wings, const World& last, const World& world,
                   int player, int screens, float part, Scene& scene);
// dogfight_effects.cpp: once a world step, from its cues and pilots
void step_dogfight_effects(DogfightView& view, const World& world);
void draw_dogfight_effects(const DogfightView& view, const World& world, int player, float part, Scene& scene);
