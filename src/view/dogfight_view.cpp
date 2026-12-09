// Monkey Dogfight's own things: the open balls (Monkey Target's wings), the missiles, the bullets
// and the items. decomp2: dogfight_draw.c, dogfight_missile.c (dogfight_missiles_draw),
// item_dogfight.c (item_dogfight_disp)
#include "view/dogfight_view.hpp"

#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "render/renderer.hpp"
#include "view/draw.hpp"
#include "view/monkeys.hpp"
#include "view/target_view.hpp"

#include "math/trig.hpp"

#include <SDL3/SDL_log.h>

// in m_dog2.gma
static constexpr int bunch_model = dogfight_bunch_model;
static constexpr int missile_model = dogfight_missile_model;
static constexpr int bullet_model = 132; // DOG_TAMA
static constexpr int trail_model = 0x75;

void read_dogfight_ahead(const DogfightView& view, SetsAhead& ahead, const Disc& disc2) {
    if (!view.loaded) {
        read_set_ahead(ahead, disc2, "init/m_dog2.gma", "init/m_dog2.tpl", SetFormat::gma2);
    }
}

void load_dogfight_view(DogfightView& view, SetsAhead& ahead, const Disc& disc, Renderer& renderer) {
    if (view.loaded) {
        return;
    }
    view.loaded = true;
    ModelSet set;
    std::string error;
    if (!take_set(ahead, disc, "init/m_dog2.gma", "init/m_dog2.tpl", SetFormat::gma2, set, error)) {
        SDL_Log("dogfight: %s", error.c_str());
        return;
    }
    view.first = renderer_upload_models(renderer, set);
    view.trail_texture = renderer_model_texture(renderer, view.first + trail_model);
    view.bunch_radius = set.models[bunch_model].radius;
    view.missile_radius = set.models[missile_model].radius;
}

static Vec3 between(Vec3 a, Vec3 b, float part) {
    return a + (b - a) * part;
}

static void draw_shots(const DogfightView& view, const World& last, const World& world, float part, Scene& scene) {
    for (int i = 0; i < max_dogfight_shots; ++i) {
        const DogfightShot& shot = world.dogfight.shots[i];
        const DogfightShot& before = last.dogfight.shots[i];
        if (!shot.used || shot.stopped) {
            continue;
        }
        const Vec3 pos = before.used && before.age < shot.age ? between(before.pos, shot.pos, part) : shot.pos;
        Mtx place = shot.turn;
        place.m[0][3] = pos.x;
        place.m[1][3] = pos.y;
        place.m[2][3] = pos.z;
        if (shot.bullet) {
            // decomp2: dogfight_missiles_draw: twice the size, sorted with the see-through
            scale(place, {2, 2, 2});
            add_model(scene, view.first + bullet_model, place, Sort::translucent);
        } else {
            add_model(scene, view.first + missile_model, place, Sort::all);
        }
    }
}

static void draw_items(const DogfightView& view, const World& world, float part, Scene& scene) {
    const float steps = static_cast<float>(world.tick) + part;
    for (int i = 0; i < world.dogfight.item_count; ++i) {
        const DogfightItem& item = world.dogfight.items[i];
        if (!item.there) {
            continue;
        }
        Mtx place = translation(item.pos);
        rotate_y(place, static_cast<int>(steps * (item.kind == DogfightItemKind::missiles ? 0x80 : 0x100)));
        const bool missiles = item.kind == DogfightItemKind::missiles;
        const float size = missiles ? 8.0f : 4.0f;
        scale(place, {size, size, size});
        add_model(scene, view.first + (missiles ? missile_model : bunch_model), place, Sort::all);
    }
}

// decomp2: dogfight_draw_wings' kind, by the views on the screen: the watched ball finer
static int wings_kind(int screens, bool own) {
    switch (screens) {
    case 1:
        return own ? 0 : 2;
    case 2:
        return own ? 1 : 2;
    case 3:
        return own ? 1 : 4;
    default:
        return own ? 2 : 4;
    }
}

void draw_dogfight(const DogfightView& view, const TargetView& wings, const World& last, const World& world,
                   int player, int screens, float part, Scene& scene) {
    if (view.first < 0) {
        return;
    }
    for (int i = 0; i < max_players; ++i) {
        const Pilot& pilot = world.dogfight.pilots[i];
        if (!pilot.in || !world.balls[i].used || (pilot.back && world.tick / 4 % 2 == 0)) {
            continue;
        }
        draw_open_ball2(wings, ball_place(last.balls[i], world.balls[i], part), world.players[i].ball_colour,
                        pilot.spread, pilot.lift, false, wings_kind(screens, i == player), ball_opacity(world, player, i),
                        scene);
    }
    draw_shots(view, last, world, part, scene);
    draw_items(view, world, part, scene);
    draw_dogfight_effects(view, world, player, part, scene);
}

// decomp2: dogfightFlyPath: where the eye and the look-at sit, by the plane's way
struct FlyShot {
    Vec3 eye, look_at;
};
static constexpr std::array<FlyShot, 5> fly_shots = {{
    {{0.3f, -0.3f, 0.6f}, {0.3f, -0.3f, -20.0f}},
    {{0.0f, -0.5f, -2.0f}, {0.0f, 0.0f, 0.0f}},
    {{1.8f, 1.0f, 0.0f}, {0.0f, -0.2f, 0.0f}},
    {{-1.8f, 1.0f, 0.0f}, {0.0f, -0.2f, 0.0f}},
    {{2.5f, -1.0f, -2.5f}, {0.0f, 0.0f, 0.0f}},
}};
static constexpr int fly_rate = 60; // decomp2: lbl_80198B34

static int fly_rand(DogfightFlyover& fly) {
    fly.seed = fly.seed * 1103515245u + 12345u;
    return static_cast<int>(fly.seed >> 16 & 0x7FFF);
}

// decomp2: dogfight_fly_point: in the plane's frame, behind it by its way when it moves
static void fly_point(const Ball& ball, const FlyShot& shot, Vec3& eye, Vec3& look_at) {
    Mtx m = identity();
    if (ball.vel.x * ball.vel.x + ball.vel.z * ball.vel.z < 2.143347050754458e-05f) {
        m = to_mtx(ball.monkey);
    } else {
        rotate_y(m, static_cast<Angle>(arc_tangent(ball.vel.x, ball.vel.z) + 0x8000));
    }
    eye = transform_vector(m, shot.eye) + ball.pos;
    look_at = transform_vector(m, shot.look_at) + ball.pos;
}

// the planes the feed may show: everyone flying; in Survival not one that is out
static bool may_show(const World& world, int i) {
    return i >= 0 && i < max_players && world.balls[static_cast<std::size_t>(i)].used &&
           !(world.dogfight_rules.survival && world.dogfight.pilots[static_cast<std::size_t>(i)].out);
}

static int planes(const World& world) {
    int count = 0;
    for (int i = 0; i < max_players; ++i) {
        count += world.balls[static_cast<std::size_t>(i)].used ? 1 : 0;
    }
    return count;
}

// decomp2: dogfight_camera_flyover_start, dogfight_camera_flyover
void step_dogfight_flyover(DogfightFlyover& fly, const World& world) {
    const int count = planes(world);
    if (count == 0) {
        fly.ball = -1;
        return;
    }
    fly.last = fly.now;
    const bool fresh = fly.ball < 0 || !world.balls[static_cast<std::size_t>(fly.ball)].used;
    if (fresh) {
        fly.seed = static_cast<std::uint32_t>(world.starts) * 2654435761u + 1;
        fly.ball = fly_rand(fly) % count;
        fly.next = -1;
        fly.blend = 0;
        fly.paths[static_cast<std::size_t>(fly.ball)] = static_cast<std::uint8_t>(fly_rand(fly) % 5);
        fly.timer = fly_rate * (8 + fly_rand(fly) % 4);
    }
    if (fly.timer > 0 && --fly.timer == 0) {
        fly.next = fly_rand(fly) % count;
        if (fly.next != fly.ball && may_show(world, fly.next)) {
            fly.timer = fly_rate * (8 + fly_rand(fly) % 4);
            fly.blend = fly_rate * 3 / 2;
            fly.paths[static_cast<std::size_t>(fly.next)] = static_cast<std::uint8_t>(fly_rand(fly) % 5);
        } else {
            fly.timer = 1;
        }
    }
    Vec3 eye_a, look_a;
    const Ball& a = world.balls[static_cast<std::size_t>(fly.ball)];
    fly_point(a, fly_shots[fly.paths[static_cast<std::size_t>(fly.ball)] % 5], eye_a, look_a);
    PlayCamera& camera = fly.now;
    camera.eye = eye_a;
    camera.look_at = look_a;
    if (fly.blend > 0 && fly.next >= 0 && fly.next < max_players) {
        Vec3 eye_b, look_b;
        const Ball& b = world.balls[static_cast<std::size_t>(fly.next)];
        fly_point(b, fly_shots[fly.paths[static_cast<std::size_t>(fly.next)] % 5], eye_b, look_b);
        fly.blend -= 1;
        const float half = 0.5f * fly_rate;
        if (static_cast<float>(fly.blend) > half) {
            // the look turns to the next plane first, then the eye goes
            const float t = square_root((static_cast<float>(fly.blend) - half) / fly_rate);
            camera.look_at = look_a * t + look_b * (1 - t);
        } else if (fly.blend > 0) {
            const float t = static_cast<float>(fly.blend) / half;
            camera.look_at = look_b;
            camera.eye = eye_a * (t * t) + eye_b * (1 - t * t);
        } else {
            fly.ball = fly.next;
            fly.next = -1;
            camera.eye = eye_b;
            camera.look_at = look_b;
        }
    }
    const Vec3 way = camera.look_at - camera.eye;
    camera.rot.y = static_cast<Angle>(arc_tangent(way.x, way.z) - 0x8000);
    camera.rot.x = arc_tangent(way.y, square_root(way.x * way.x + way.z * way.z));
    camera.rot.z = 0;
    if (fresh) {
        fly.last = fly.now;
    }
}
