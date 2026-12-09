#include "view/race_view.hpp"

#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "world/collide.hpp"
#include "world/race_courses.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

// in test/init/m_race
inline constexpr int model_speed_plate = 10;
inline constexpr int model_ice_cube = 20;
inline constexpr int model_odd_ball = 21;
inline constexpr int model_peel = 0x3C;
inline constexpr int model_map_racer = 0x40; // and the next three
inline constexpr int model_bomb = 0x44;
inline constexpr int model_box = 0x45;
inline constexpr int model_smoke = 0x6C; // 32 of them
inline constexpr int model_ice_shot = 0x8C;
inline constexpr int model_odd_shot = 0x8D;
// in game 2's init/m_race, which has the ones above at the same places too
inline constexpr int model2_ring = 0x08;     // RECOVER_PLATE
inline constexpr int model2_gravity = 0x26;  // G_BOM08
// ITEM_A to ITEM_H, the items by their bits
inline constexpr int model2_items[8] = {0x09, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C};
// in the common set
inline constexpr int model_computer_mark = 88;
// in game 2's: the computer's marker in one view and in a split one. decomp2: race2_find_models
inline constexpr int common2_com_marks[2] = {9, 10};
inline constexpr int model_ring = 90;

Colour racer_colour(const World& world, int racer) {
    static constexpr Colour colours[ball_colours] = {
        {1, 0.39f, 0.39f}, {0.39f, 0.39f, 1}, {1, 1, 0.39f},       {0.39f, 1, 0.39f},
        {0.75f, 0.4f, 1},  {0.4f, 0.85f, 1},  {1, 0.65f, 0.3f},    {0.55f, 0.45f, 1},
        {1, 0.45f, 0.8f},  {0.75f, 1, 0.35f}};
    return colours[world.players[racer].ball_colour % ball_colours];
}

bool racer_hidden(const World& world, int racer) {
    return world.race.racers[racer].respawning && (world.tick & 4) != 0;
}

bool racer_without_ball(const World& world, int racer) {
    const Racer& r = world.race.racers[racer];
    return r.hit_steps > 0 &&
           (r.hit_by == RacePower::ice || r.hit_by == RacePower::icosahedron);
}

// on any thread: it only reads the discs
static RaceFiles read_race_files(const Disc& disc, const Disc& disc2) {
    RaceFiles files;
    std::vector<std::uint8_t> gma, tpl;
    std::string error;
    files.has_set2 = disc_read(disc2, "init/m_race.gma", gma, error) && disc_read(disc2, "init/m_race.tpl", tpl, error) &&
                     load_gma(gma, tpl, files.set2, error, 2);
    ModelSet common2;
    if (disc_read(disc2, "init/common.gma", gma, error) && disc_read(disc2, "init/common.tpl", tpl, error) &&
        load_gma(gma, tpl, common2, error, 2) && common2.models.size() > common2_com_marks[1]) {
        const Model marks[2] = {common2.models[common2_com_marks[0]], common2.models[common2_com_marks[1]]};
        files.marks2 = just_models(common2, marks);
        files.has_marks2 = true;
    }
    files.has_set = disc_read(disc, "test/init/m_race.gma", gma, error) &&
                    disc_read(disc, "test/init/m_race.tpl", tpl, error) && load_gma(gma, tpl, files.set, error);
    if (!files.has_set) {
        std::fprintf(stderr, "race: %s\n", error.c_str());
    }
    return files;
}

void read_race_ahead(RaceView& view, const Disc& disc, const Disc& disc2) {
    if (!view.tried && !view.reading.valid()) {
        view.reading = std::async(std::launch::async, read_race_files, std::cref(disc), std::cref(disc2));
    }
}

static void load(RaceView& view, const Disc& disc, const Disc& disc2, Renderer& renderer) {
    view.tried = true;
    const RaceFiles files = view.reading.valid() ? view.reading.get() : read_race_files(disc, disc2);
    if (files.has_set2) {
        for (const Model& model : files.set2.models) {
            view.radius2.push_back(model.radius);
        }
        view.models2 = renderer_upload_models(renderer, files.set2);
    }
    if (files.has_marks2) {
        for (int i = 0; i < 2; ++i) {
            view.com_mark2_radius[i] = files.marks2.models[static_cast<std::size_t>(i)].radius;
            view.com_mark2_centre[i] = files.marks2.models[static_cast<std::size_t>(i)].centre;
        }
        view.com_marks2 = renderer_upload_models(renderer, files.marks2);
    }
    if (!files.has_set) {
        return;
    }
    for (const Model& model : files.set.models) {
        view.radius.push_back(model.radius);
    }
    view.models = renderer_upload_models(renderer, files.set);
}

static ModelDraw& add(Scene& scene, ModelId model, const Mtx& place) {
    ModelDraw& draw = scene.models.emplace_back();
    draw.model = model;
    draw.transform = place;
    return draw;
}

static Vec3 between(Vec3 from, Vec3 to, float part) {
    const Vec3 way = to - from;
    return sum_of_squares(way) > 16 ? to : from + way * part;
}

static Vec3 ball_pos(const World& last, const World& world, int racer, float part) {
    return between(last.balls[racer].pos, world.balls[racer].pos, part);
}

// facing the camera. decomp: mathutil_mtxA_sq_from_identity
static Mtx billboard(const Scene& scene, Vec3 pos, float size) {
    Mtx m = identity();
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            m.m[row][column] = scene.camera.m[column][row];
        }
    }
    m.m[0][3] = pos.x;
    m.m[1][3] = pos.y;
    m.m[2][3] = pos.z;
    scale(m, {size, size, size});
    return m;
}

// how much bigger than it is something a unit tall has to be, to be at least and at most so many of
// the original's 480 pixels
static float sized(const Scene& scene, Vec3 pos, float least, float most) {
    const Vec3 seen = transform_point(scene.camera, pos);
    const float away = length(seen) * std::tan(scene.fov_y * 3.14159265f / 360);
    const float pixels = 240 * scene.rect[3] / std::max(away, 0.001f);
    return pixels < least ? least / pixels : pixels > most ? most / pixels : 1;
}

// decomp: race_item_draw
static void draw_item(const RaceView& view, bool two, const RaceItem& item, float part, Scene& scene) {
    int model = model_box;
    float lower = -0.2f / 1.5f; // of its size
    switch (item.kind) {
    case RaceItemKind::none:
        return;
    case RaceItemKind::box:
        if (item.steps_left < 60 && (item.steps_left & 8)) {
            return;
        }
        break;
    case RaceItemKind::course_box:
        break;
    case RaceItemKind::gravity:
        model = model2_gravity;
        lower = 0;
        break;
    case RaceItemKind::bomb:
        model = model_bomb;
        lower = 0;
        break;
    case RaceItemKind::ice:
        model = model_ice_shot;
        lower = 0;
        break;
    case RaceItemKind::icosahedron:
        model = model_odd_shot;
        lower = 0;
        break;
    case RaceItemKind::peel:
        model = model_peel;
        lower = 1;
        break;
    }
    Vec3 pos = between(item.prev_pos, item.pos, part);
    pos.y -= lower * item.radius;
    float opacity = 1;
    if (item.kind != RaceItemKind::peel) {
        const float z = transform_point(scene.camera, pos).z;
        opacity = std::min(-((0.1f + z + item.radius) / item.radius), 1.0f);
    }
    if (opacity <= 0 || item.radius < 0.001f) {
        return;
    }
    Mtx place = translation(pos);
    rotate_y(place, item.rot.y);
    rotate_x(place, item.rot.x);
    rotate_z(place, item.rot.z);
    const std::vector<float>& radius = two ? view.radius2 : view.radius;
    const float size = item.radius / std::max(radius[static_cast<std::size_t>(model) % radius.size()], 0.01f);
    scale(place, {size, size, size});
    ModelDraw& draw = add(scene, (two ? view.models2 : view.models) + model, place);
    draw.colour.a = opacity;
    if (opacity < 1) {
        draw.sort = Sort::all;
    }
}

// what it is in, and the smoke of a star. decomp: race_draw_hit_models, race_draw_dash_glow
static void draw_racer(const RaceView& view, const World& last, const World& world, int index,
                       float part, Scene& scene) {
    const Racer& racer = world.race.racers[index];
    const Ball& ball = world.balls[index];
    const Vec3 pos = ball_pos(last, world, index, part);
    if (racer_without_ball(world, index) && !racer_hidden(world, index)) {
        const bool ice = racer.hit_by == RacePower::ice;
        Mtx place = ice ? to_mtx(racer.cube) : ball.transform;
        place.m[0][3] = pos.x;
        place.m[1][3] = pos.y;
        place.m[2][3] = pos.z;
        add(scene, view.models + (ice ? model_ice_cube : model_odd_ball), place);
    }
    if (racer.star_steps > 0) {
        float size = std::min(static_cast<float>(racer.star_steps) / 30, 1.0f);
        const float speed = length(ball.vel);
        if (speed < 0.1388889f) {
            size *= std::min(speed / 0.1388889f + 0.5f, 1.0f);
        }
        Vec3 at = speed > 0 ? pos + with_length(ball.vel, -0.5f * racer.radius) : pos;
        at.y -= racer.radius;
        Mtx place = billboard(scene, at, size);
        translate(place, {0, 0, 0.001f + 2 * racer.radius});
        const int frame = static_cast<int>((world.tick + static_cast<std::uint32_t>(index) * 5) & 31);
        add(scene, view.models + model_smoke + frame, place);
    }
}

// lying on the floor
static Mtx on_floor(const FloorHit& floor) {
    Mtx place = to_mtx(quat_between({0, 0, 1}, floor.normal));
    place.m[0][3] = floor.pos.x;
    place.m[1][3] = floor.pos.y + 0.02f;
    place.m[2][3] = floor.pos.z;
    return place;
}

static void add_ring(const BallModels& balls, const Mtx& place, Scene& scene) {
    ModelDraw& draw = add(scene, balls.first + model_ring, place);
    draw.colour = {1, 1, 0.3f, 1};
    draw.depth_write = false;
}

// decomp: race_flash_draw, race_ring_draw, race_mark_draw
static void draw_effects(const RaceView& view, const BallModels& balls, const Stage& stage,
                         const World& world, int index, int player, Scene& scene) {
    const Racer& racer = world.race.racers[index];
    const Ball& ball = world.balls[index];
    const int steps = racer.flash_steps;
    if (steps > 0 && steps <= 39) {
        Vec3 pos = racer.flash_pos;
        if (index == player) {
            pos = ball.pos;
            pos.y -= 1;
        }
        // 1 to 6 are models 0x46 to 0x4B, 7 is 0x39, then on from 0x4C
        const int model = steps <= 6 ? 0x45 + steps : steps == 7 ? 0x39 : 0x44 + steps;
        Mtx place = billboard(scene, pos, 1);
        translate(place, {0, 0, 1});
        const float size = 4 * sized(scene, pos, 60, 1e9f);
        scale(place, {size, size, size});
        add(scene, view.models + model, place);
    }
    if (steps > 0) {
        const float t = static_cast<float>(steps);
        const float size = t < 17.5f ? 0.5f + 0.2f * t : 4 - 0.3f * (t - 17.5f);
        const FloorHit floor = find_floor(world, stage, racer.flash_pos);
        if (size > 0 && floor.hit) {
            Mtx place = on_floor(floor);
            scale(place, {size, size, size});
            add_ring(balls, place, scene);
        }
    }
    if (racer.mark_steps > 0) {
        const FloorHit floor = find_floor(world, stage, ball.pos - ball.vel * 0.5f);
        const float t = static_cast<float>(racer.mark_steps);
        const float size = 1.5f * (t > 10 ? 1 - (t - 10) / 10 : t > 5 ? 1 : t / 5);
        if (floor.hit) {
            Mtx place = on_floor(floor);
            place.m[1][3] += 0.1f;
            const Vec3 way = inverse_vector(place, ball.vel);
            rotate_z(place, arc_tangent(way.y, way.x));
            scale(place, {3 * size, size, size});
            add_ring(balls, place, scene);
        }
    }
}

// over the computer's; the others have their names (src/screens/names.cpp). decomp: race_draw_markers
static void draw_mark(const BallModels& balls, const World& last, const World& world, int index,
                      float part, Scene& scene) {
    Vec3 pos = ball_pos(last, world, index, part);
    pos.y += world.race.racers[index].radius;
    // the original's 30 to 80 pixels is a wall in front of you on a wide screen: smaller, and gone
    // when it is right by the camera
    const Mtx place = billboard(scene, pos, sized(scene, pos, 24, 40));
    const float away = length(transform_point(scene.camera, pos));
    ModelDraw& draw = add(scene, balls.first + model_computer_mark, place);
    draw.colour = racer_colour(world, index);
    draw.colour.a = std::clamp((away - 2.5f) / 3, 0.0f, 1.0f);
    draw.sort = Sort::all;
}

// a racer by or behind the camera: its marker's size and place at the bottom of the view, in the
// camera's space; false when it is too far back. decomp2: race2_marker_edge, race2_screen_to_view
static bool mark2_edge(const Scene& scene, float tan_y, Vec3& seen, float& size) {
    if (seen.z > 20) {
        return false;
    }
    size = 0.03f * std::min(0.3f + (1 - seen.z / 20), 1.0f);
    const float width = 640 * scene.rect[2];
    const float height = 480 * scene.rect[3];
    const float x = 0.5f * width * (1 + seen.x * tan_y);
    const float y = height - 10;
    const float k = 0.15f * tan_y / (0.5f * height);
    seen = {k * (x - 0.5f * width), -k * (y - 0.5f * height), -0.15f};
    return true;
}

struct Mark2 {
    Vec3 seen; // in the camera's space
    float size;
    int tip;   // turned back about x
    int racer;
    float alpha;
};

// game 2's: over every other computer, 20 to 70 of the original's 480 pixels tall; one by or behind
// the camera sits at the bottom of the view, tipped back. Ours: one mostly behind a nearer one on
// the screen fades out, so a crowd at the start isn't a pile of COMs. decomp2: race2_draw_markers,
// race2_marker_scale, race2_draw_marker
static void draw_marks2(const RaceView& view, const World& last, const World& world, int player, float part,
                        Scene& scene) {
    const Race& race = world.race;
    if (view.com_marks2 < 0 || race.racers[player].finished) {
        return;
    }
    const int split = scene.rect[2] < 1 || scene.rect[3] < 1 ? 1 : 0;
    const float tan_y = std::tan(scene.fov_y * 3.14159265f / 360);
    std::vector<Mark2> marks;
    for (int i = 0; i < max_players; ++i) {
        const Racer& racer = race.racers[i];
        if (i == player || racer.out || !racer.cpu) {
            continue;
        }
        const Vec3 pos = ball_pos(last, world, i, part);
        const Vec3 top_pos = pos + Vec3{0, racer.radius, 0};
        const Vec3 top = transform_point(scene.camera, top_pos);
        Vec3 centre = transform_point(scene.camera, pos);
        const float size = sized(scene, top_pos, 20, 70);
        float edge_size = 0;
        if (centre.z < -4) {
            marks.push_back({top, size, 0, i, 1});
        } else if (centre.z > -1) {
            if (mark2_edge(scene, tan_y, centre, edge_size)) {
                centre.z -= 0.001f * static_cast<float>(i);
                marks.push_back({centre, edge_size, -0x3800, i, 1});
            }
        } else if (mark2_edge(scene, tan_y, centre, edge_size)) {
            float t = std::clamp((centre.z + 1) / -3, 0.0f, 1.0f);
            t = t * t * t * (t * t * t);
            centre.z -= 0.001f * static_cast<float>(i);
            marks.push_back({centre + (top - centre) * t, edge_size + t * (size - edge_size),
                             -static_cast<int>(14336 * (1 - t)), i, 1});
        } else {
            marks.push_back({top, size, 0, i, 1});
        }
    }
    // nearest first; each fades as it goes under one nearer that is shown
    std::sort(marks.begin(), marks.end(), [](const Mark2& a, const Mark2& b) {
        return a.seen.z != b.seen.z ? a.seen.z > b.seen.z : a.racer < b.racer;
    });
    const Vec3 middle = view.com_mark2_centre[split];
    const float radius = view.com_mark2_radius[split];
    auto on_screen = [&](const Mark2& mark, float& r) {
        const float depth = std::max(-mark.seen.z, 0.001f) * tan_y;
        r = radius * mark.size / depth;
        return Vec3{(mark.seen.x + middle.x * mark.size) / depth, (mark.seen.y + middle.y * mark.size) / depth, 0};
    };
    for (std::size_t i = 0; i < marks.size(); ++i) {
        float r = 0;
        const Vec3 at = on_screen(marks[i], r);
        float covered = 0;
        for (std::size_t j = 0; j < i; ++j) {
            float r2 = 0;
            const Vec3 at2 = on_screen(marks[j], r2);
            // from just touching to well over; one half faded counts for less
            const float reach = 0.9f * (r + r2);
            const float under = std::clamp((reach - length(at - at2)) / (0.15f * reach), 0.0f, 1.0f);
            covered = std::max(covered, under * std::clamp(2 * marks[j].alpha - 1, 0.0f, 1.0f));
        }
        marks[i].alpha = 1 - covered;
    }
    for (const Mark2& mark : marks) {
        if (mark.alpha <= 0) {
            continue;
        }
        Mtx place = billboard(scene, inverse_point(scene.camera, mark.seen), 1);
        rotate_x(place, mark.tip);
        scale(place, {mark.size, mark.size, mark.size});
        ModelDraw& draw = add(scene, view.com_marks2 + split, place);
        draw.colour = racer_colour(world, mark.racer);
        draw.colour.a = mark.alpha;
        draw.sort = Sort::all;
    }
}

// decomp: race_draw_new_item
static void draw_new_item(const RaceView& view, const World& last, const World& world, int index,
                          float part, Scene& scene) {
    static constexpr int models[10] = {-1, 0x13, 0x10, 0x0D, 0x11, 0x0F, 0x0E, 0x0C, 0x12, 0x0B};
    const Racer& racer = world.race.racers[index];
    if (racer.finished || racer.new_item_steps == 0 || (racer.new_item_steps & 8)) {
        return;
    }
    if (world.race.game == Game::two) {
        // decomp2: race2_draw_new_item
        std::uint16_t newest2 = 0;
        for (std::uint16_t item : racer.held2) {
            newest2 = item != 0 ? item : newest2;
        }
        int bit = 0;
        while (bit < 7 && (newest2 >> bit) != 1) {
            ++bit;
        }
        if (newest2 != 0 && view.models2 >= 0) {
            Vec3 pos = ball_pos(last, world, index, part);
            pos.y += 0.01f + racer.radius;
            add(scene, view.models2 + model2_items[bit], billboard(scene, pos, 0.7f));
        }
        return;
    }
    RacePower newest = RacePower::none;
    for (RacePower power : racer.held) {
        newest = power != RacePower::none ? power : newest;
    }
    const int model = models[static_cast<int>(newest)];
    if (model < 0) {
        return;
    }
    Vec3 pos = ball_pos(last, world, index, part);
    pos.y += 0.01f + racer.radius;
    add(scene, view.models + model, billboard(scene, pos, 0.7f));
}

void draw_race(RaceView& view, const StageView& stage_view, const BallModels& balls,
               const Disc& disc, const Disc& disc2, Renderer& renderer, const Stage& stage, const World& last,
               const World& world, int player, float part, Scene& scene) {
    if (!view.tried) {
        load(view, disc, disc2, renderer);
    }
    const Race& race = world.race;
    const bool two = race.game == Game::two && view.models2 >= 0;
    if (view.models < 0) {
        return;
    }
    const RaceCourse& course = race_course(race.game, race.track);

    // the sign over the line, out of the stage's own models (the first set), and the plates. decomp: race_draw_course_objs
    if (!stage_view.sets.empty() && course.sign >= 0) {
        const bool last_lap = race.racers[player].lap + 1 >= race.laps;
        add(scene, stage_view.sets.front() + (last_lap ? course.last_lap_sign : course.sign),
            identity());
    }
    for (const RacePlate& plate : stage.race.dash_plates) {
        add(scene, (two ? view.models2 : view.models) + model_speed_plate, placed(plate.pos, plate.rot));
    }
    // game 2's rings, and its winners' stands once this player is done. decomp2: race2_draw_course_objs
    for (const RacePlate& ring : stage.race.rings) {
        if (two) {
            add(scene, view.models2 + model2_ring, placed(ring.pos, ring.rot));
        }
    }
    if (race.game == Game::two && race.racers[player].finished) {
        static constexpr const char* stands[max_players] = {"WINSTAGE_1ST", "WINSTAGE_2ND", "WINSTAGE_3RD",
                                                            "WINSTAGE_4TH", "WINSTAGE_5TH", "WINSTAGE_6TH",
                                                            "WINSTAGE_7TH", "WINSTAGE_8TH"};
        for (const auto& [name, model] : stage_view.models) {
            for (const char* stand : stands) {
                const std::size_t n = std::char_traits<char>::length(stand);
                if (name.size() >= n && name.compare(name.size() - n, n, stand) == 0 && model.id >= 0) {
                    add(scene, model.id, identity());
                }
            }
        }
    }

    for (const RaceItem& item : race.items) {
        draw_item(view, two, item, part, scene);
    }
    for (int i = 0; i < max_players; ++i) {
        draw_racer(view, last, world, i, part, scene);
        draw_effects(view, balls, stage, world, i, player, scene);
        if (race.racers[i].cpu && i != player && !two) {
            draw_mark(balls, last, world, i, part, scene);
        }
    }
    if (two) {
        draw_marks2(view, last, world, player, part, scene);
    }
    draw_new_item(view, last, world, player, part, scene);

    // falling: the view widens. decomp: race_camera_fall
    const Racer& own = race.racers[player];
    if (own.state == RacerState::fallen) {
        scene.fov_y += 30 * static_cast<float>(60 - std::min<int>(own.state_steps, 60)) / 60;
    }
}

bool race_fly_by(const Stage& stage, const World& world, int player, float part, Mtx& camera) {
    const Race& race = world.race;
    if (world.screen != Screen::race || race.phase != RacePhase::intro || race.started == 0 ||
        stage.race.path.x.empty()) {
        return false;
    }
    const int total = race.mode == RaceMode::grand_prix ? race_round_intro_steps : race_intro_steps;
    const float t = std::clamp((static_cast<float>(total - race.phase_steps) + part) / static_cast<float>(total), 0.0f, 1.0f);
    const float left = 1 - t;
    const float u = left * left * (3 - 2 * left); // slowing down to the racers
    const float start = race.racers[player].dist;
    const float along = 25 * u;
    Vec3 eye = path_point(stage.race.path, race_wrap(start + 1 + along));
    eye.y += 1.2f + 9 * u;
    Vec3 look = path_point(stage.race.path, race_wrap(start - 3 + along));
    look.y += 0.5f;
    const Vec3 way = look - eye;
    camera = identity();
    rotate_x(camera, -arc_tangent(way.y, std::sqrt(way.x * way.x + way.z * way.z)));
    rotate_y(camera, -(arc_tangent(way.x, way.z) - 0x8000));
    translate(camera, -eye);
    return true;
}

// decomp: race_hud_draw_map
void draw_race_map(const RaceView& view, const StageView& stage_view, const World& last,
                   const World& world, int player, float part, float aspect, Scene& scene) {
    if (view.models < 0 || stage_view.sets.empty()) {
        return;
    }
    const RaceCourse& course = race_course(world.race.game, world.race.track);
    scene.clear = false;
    if (course.map_model < 0) {
        return; // game 2's map is a picture: the HUD's
    }
    scene.camera = identity();
    scene.near_z = 0.01f;
    scene.ambient = {1, 1, 1, 1};

    // to the left edge of a wide window
    Vec3 pos = course.map_pos;
    const float half_height = -pos.z * std::tan(3.14159265f / 6);
    pos.x -= std::max(aspect - 4.0f / 3.0f, 0.0f) * half_height;
    Mtx map = translation(pos);
    rotate_z(map, course.map_turn);
    rotate_x(map, 0x4000);
    scale(map, {course.map_scale, course.map_scale, course.map_scale});
    add(scene, stage_view.sets.front() + course.map_model, map).sort = Sort::none;

    // the racers, this player's bigger and over the others
    for (int n = 0; n < max_players; ++n) {
        const int i = n < player ? n : n + 1 < max_players ? n + 1 : player;
        const Ball& ball = world.balls[i];
        Vec3 at = ball_pos(last, world, i, part);
        at.y = 0;
        Mtx place = map;
        translate(place, at);
        // where it moved this step, or where the monkey faces when it hardly did
        Vec3 moved = ball.pos - ball.prev_pos;
        if (dot(moved, moved) < 2.143347e-05f) {
            moved = transform_vector(to_mtx(ball.monkey), {-1, 0, 0});
        }
        rotate_y(place, arc_tangent(moved.x, moved.z) + 0xC000);
        const float size = (i == player ? 3.0f : 1.8f) * 0.0001f / course.map_scale;
        scale(place, {size, size, size});
        ModelDraw& draw = add(scene, view.models + model_map_racer + i % 4, place);
        draw.sort = Sort::none;
        draw.depth_test = false;
    }
}
