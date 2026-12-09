#include "view/commend_view.hpp"

#include "disc/disc.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/draw.hpp"

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <cmath>
#include <string_view>

namespace {

constexpr int commend_scene = 26;
constexpr int ape_detail = 2; // the "l" models, as the party games' apes
// game 2's common.gma models we take, in this order
constexpr int common_models[] = {1, 3, 5, 7, 9, 103, 0x46, 0x47, 0x48, 0x49, 0x4A, 95, 97, 37, 0x2F};
constexpr int common_tag_com = 4, common_shadow = 5, common_paper = 6, common_shine = 11, common_bend = 12,
              common_star = 13, common_spark = 14;
constexpr int prize_model = 47, floor_model = 48, base_model = 43, row_model = 52, winner_podium = 5;
constexpr int podium_models[5] = {0, 1, 2, 3, 4};
constexpr float shadow_sizes[5] = {0.25f, 0.25f, 0.15f, 0.35f, 0.0f};
constexpr Colour ball_colours[5] = {{1, 0, 0, 1}, {0, 0.3f, 1, 1}, {1, 0.9f, 0, 1}, {0, 0.8f, 0, 1}, {0, 0.8f, 0.8f, 1}};
constexpr int voices[4] = {0x1B, 0x58, 0x3F, 0x1C}; // by rank

// decomp2: letterModelIds, from '0'
constexpr std::int8_t letter_models[] = {
    0x2A, 0x1A, 0x23, 0x22, 0x0F, 0x0E, 0x20, 0x1F, 0x0B, 0x18, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C,
    0x0C, 0x0C, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0D, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16,
    0x17, 0x19, 0x1B, 0x1C, 0x1D, 0x1E, 0x21, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x00,
};

struct MessageLook {
    const char* text;
    float y, size;
    bool congratulations_above;
};

// decomp2: commendMessages
constexpr MessageLook messages[commend_messages] = {
    {"CONGRATULATIONS:", 1.65f, 0.25f, false}, {"CONGRATULATIONS:", 1.9f, 0.22f, false},
    {"YOU LOSE", 1.55f, 0.32f, false},         {"YOU RETIRE", 1.05f, 0.32f, false},
    {"COM WINS", 1.43f, 0.32f, true},          {"1P WINS", 1.43f, 0.32f, true},
    {"2P WINS", 1.43f, 0.32f, true},           {"3P WINS", 1.43f, 0.32f, true},
    {"4P WINS", 1.43f, 0.32f, true},           {"DRAW GAME", 1.23f, 0.32f, true},
    {"RANK IN", 1.43f, 0.32f, true},           {"", 0, 0, false},
    {"YOU WIN", 1.43f, 0.32f, true},
};

// the letters' turn (degrees) over 200 frames. decomp2: letterTurn
const std::vector<Keyframe> letter_turn = {
    {Ease::cubic, 0.0f, 0.0f, -1.0f, -0.78255f},
    {Ease::cubic, 18.389418f, -62.61891f, -2.58385f, -2.58385f},
    {Ease::cubic, 35.516823f, -74.26487f, 0.187235f, 0.187235f},
    {Ease::cubic, 49.63942f, -50.972954f, 3.229811f, 3.229811f},
    {Ease::cubic, 79.38702f, 337.22568f, 7.438351f, 7.438351f},
    {Ease::cubic, 139.48317f, 329.4617f, 0.0f, 0.0f},
    {Ease::cubic, 200.0f, 360.0f, 0.0f, -1.0f},
};

int roll(std::uint32_t& luck) {
    luck = luck * 0x41C64E6Du + 0x3039u;
    return static_cast<int>((luck >> 16) & 0x7FFF);
}

float roll_part(std::uint32_t& luck) {
    return static_cast<float>(roll(luck)) / 32767.0f;
}

Mtx turned_y(Vec3 pos, int yaw) {
    Mtx m = translation(pos);
    rotate_y(m, yaw);
    return m;
}


Vec3 lerp(Vec3 a, Vec3 b, float t) {
    return a + (b - a) * t;
}

void add_model(Scene& scene, ModelId model, const Mtx& m, Colour colour = {1, 1, 1, 1}, Sort sort = Sort::translucent) {
    if (model < 0) {
        return;
    }
    ModelDraw& draw = scene.models.emplace_back();
    draw.model = model;
    draw.transform = m;
    draw.colour = colour;
    draw.sort = sort;
}

ModelId set_model(const CommendView& view, int index) {
    return view.first >= 0 && index >= 0 && index < view.count ? view.first + index : -1;
}

ModelId common_model(const CommendView& view, int index) {
    return view.common >= 0 ? view.common + index : -1;
}

// decomp2: fn_1_E67D0: the ground about the podiums and their tops
bool paper_floor(const Commend& commend, Vec3 pos, float& y) {
    bool found = false;
    if (pos.x >= -2.5f && pos.x <= 1.5f && pos.z >= -0.5f && pos.z <= 0.5f) {
        found = true;
        y = -0.05f;
    }
    for (int i = 0; i < commend.count; ++i) {
        const Vec3 p = commend_spot(commend, i);
        if (pos.x >= p.x - 0.5f && pos.z >= p.z - 0.5f && pos.x <= p.x + 0.5f && pos.z <= p.z + 0.5f) {
            found = true;
            y = p.y;
        }
    }
    if (commend.flags & commend_extra) {
        const Vec3 p = commend_spot(commend, 4);
        if (pos.x >= p.x - 0.5f && pos.z >= p.z - 0.5f && pos.x <= p.x + 0.5f && pos.z <= p.z + 0.5f) {
            found = true;
            y = p.y;
        }
    }
    return found;
}

// decomp2: event_commend_tick's confetti: over the winners, or the middle ape, or the row
void add_papers(CommendView& view, const Commend& commend) {
    Vec3 over{};
    float size = 0;
    if (commend.flags & commend_lineup) {
        over = commend_middle(commend);
        size = 3.6f;
    } else if (commend.flags & commend_extra) {
        over = commend_spot(commend, 4);
        size = 0.4f;
    } else {
        float low = 0, high = 0;
        int found = 0;
        for (int i = 0; i < commend.count; ++i) {
            if (commend.rank[i] != 0) {
                continue;
            }
            const Vec3 p = commend_spot(commend, i);
            low = found == 0 ? p.x : std::min(low, p.x);
            high = found == 0 ? p.x : std::max(high, p.x);
            over.z = p.z;
            found += 1;
        }
        if (found == 0) {
            return;
        }
        over.x = 0.5f * (low + high);
        size = 0.4f + (high - low);
    }
    Mtx m = translation({over.x, 3.8f, over.z});
    for (int n = (commend.flags & commend_less_paper) ? 1 : 2; n > 0; --n) {
        const float out = 0.5f * size * (1 + roll_part(view.luck));
        rotate_y(m, roll(view.luck) & 0x7FFF);
        rotate_x(m, roll(view.luck) & 0x7FFF);
        CommendPaper& paper = view.papers.emplace_back();
        paper.pos = paper.last_pos = transform_point(m, {0, 0, out});
        paper.vel = {0, 0, 0};
        for (int i = 0; i < 3; ++i) {
            paper.turn[i] = paper.last_turn[i] = roll(view.luck) & 0x7FFF;
            paper.spin[i] = 0;
        }
        paper.steps = static_cast<int>(210 + 60 * roll_part(view.luck));
        paper.size = 0.2f + 0.3f * roll_part(view.luck);
        paper.model = roll(view.luck) % 5;
        paper.lying = false;
    }
}

Mtx paper_turn(const int turn[3]) {
    Mtx m = identity();
    rotate_y(m, turn[1]);
    rotate_x(m, turn[0]);
    rotate_z(m, turn[2]);
    return m;
}

// decomp2: effect_commendfrag_main: falls flat-on against the air, flutters, lands on a podium
void step_paper(CommendPaper& paper, const Commend& commend) {
    paper.last_pos = paper.pos;
    std::copy(paper.turn, paper.turn + 3, paper.last_turn);
    paper.steps -= 1;
    paper.vel.y -= 0.004f;
    const Vec3 face = transform_vector(paper_turn(paper.turn), {0, 1, 0});
    paper.vel = (paper.vel - face * (0.7f * dot(face, paper.vel))) * 0.95f;
    paper.pos = paper.pos + paper.vel;
    const float flutter = 2560.0f / paper.size;
    paper.spin[0] += static_cast<int>(flutter * (paper.vel.x + paper.vel.y));
    paper.spin[1] += static_cast<int>(flutter * (paper.vel.y + paper.vel.z));
    paper.spin[2] += static_cast<int>(flutter * (paper.vel.z + paper.vel.x));
    for (int i = 0; i < 3; ++i) {
        paper.spin[i] -= paper.spin[i] >> 5;
        paper.turn[i] = static_cast<std::int16_t>(paper.turn[i] + paper.spin[i]);
    }
    if ((paper.steps & 0xF) == 0) {
        float y = 0;
        paper.lying = paper_floor(commend, paper.pos, y) && y > paper.pos.y - 1.0f;
        paper.floor = {paper.pos.x, y, paper.pos.z};
    }
    if (!paper.lying) {
        return;
    }
    // on the floor: kept above it, its fall stopped, turning to lie flat
    const float flat = std::abs(dot(face, {0, 1, 0}));
    const float rest = 0.1f * (1 - flat) + 0.01f;
    const float height = paper.pos.y - paper.floor.y;
    if (height < rest) {
        paper.pos.y += rest - height;
        if (paper.vel.y < 0) {
            const float up = -paper.vel.y;
            paper.vel.y += up;
            paper.vel.x -= flat * 0.125f * paper.vel.x;
            paper.vel.z -= flat * 0.125f * paper.vel.z;
            paper.vel.y += up / 2;
        }
        Vec3 want = face.y < 0 ? Vec3{0, -1, 0} : Vec3{0, 1, 0};
        Vec3 up = with_length(want * 0.05f + face * 0.95f, 1);
        Mtx unturn = identity();
        rotate_y(unturn, -paper.turn[1]);
        up = transform_vector(unturn, up);
        const int was_x = paper.turn[0], was_z = paper.turn[2];
        paper.turn[0] = arc_tangent(up.z, up.y);
        paper.turn[2] = -arc_tangent(up.x, square_root(up.z * up.z + up.y * up.y));
        paper.spin[0] = (paper.spin[0] >> 2) + (static_cast<std::int16_t>(paper.turn[0] - was_x) >> 2);
        paper.spin[1] -= paper.spin[1] >> 4;
        paper.spin[2] = (paper.spin[2] >> 2) + (static_cast<std::int16_t>(paper.turn[2] - was_z) >> 2);
    }
}

bool motion_wrapped(const Ape& ape, float last) {
    return ape_frame(ape) + 0.5f < last || (ape.flags & 0x2000) != 0;
}

// decomp2: fn_1_140B1C (RC_COMMEND): the rank's motions; the winner waits through 8 turns after the
// visits, then holds the prize up and keeps it; a voice as the camera looks
void step_ape_part(CommendView& view, const Commend& commend, int i) {
    Ape& ape = view.apes[static_cast<std::size_t>(i)];
    const ApeCharacter& files = view.characters[static_cast<std::size_t>(commend.chara[i] & 3)];
    int& step = view.step[static_cast<std::size_t>(i)];
    int& loops = view.loops[static_cast<std::size_t>(i)];
    const float last = view.last_frame[static_cast<std::size_t>(i)];
    const int pose = commend.pose[i];
    switch (step) {
    case 0: {
        int sub = 0;
        switch (pose) {
        case 0:
            step = 1;
            break;
        default:
            sub = 1 + pose * 2 + (roll(view.luck) & 1);
            step = 3;
            break;
        }
        ape_ask(ape, files, commend_scene, 0, sub);
        loops = 0;
        break;
    }
    case 1:
        if (commend_visits_done(commend) && motion_wrapped(ape, last)) {
            loops += 1;
        }
        if (loops >= 8) {
            ape_ask(ape, files, commend_scene, 0, 1);
            step = 2;
        }
        break;
    case 2:
        // decomp2: GonGon's cheer sees stars at its frame 186 (effect 0x17, effect_piyo)
        if ((commend.chara[i] & 3) == 3 && ape.now_sub == 1 && last < 186 && ape_frame(ape) >= 186) {
            view.dizzy[static_cast<std::size_t>(i)] = true;
        }
        if (ape.now_sub == 1 && motion_wrapped(ape, last)) {
            ape_ask(ape, files, commend_scene, 0, 2);
            step = 3;
        }
        break;
    default:
        break;
    }
    const unsigned mask = commend_looked_at(commend);
    const unsigned own = 1u << (commend.player[i] & 7);
    if ((mask == own || ((mask & own) && roll(view.luck) % 3 == 0)) && ape_frame(ape) < 1) {
        view.voices.push_back({voices[pose & 3], commend.chara[i] & 3});
    }
}

} // namespace

Mtx commend_podiums(const Commend& commend) {
    return turned_y(commend.place, commend.yaw);
}

void step_commend_papers(CommendView& view, const Commend& commend) {
    if (!(commend.flags & commend_no_paper)) {
        add_papers(view, commend);
    }
    for (CommendPaper& paper : view.papers) {
        step_paper(paper, commend);
    }
    std::erase_if(view.papers, [](const CommendPaper& paper) { return paper.steps <= 0; });
}

void draw_commend_papers(const CommendView& view, const Mtx& base, ModelId first, float part, Scene& scene) {
    for (const CommendPaper& paper : view.papers) {
        int turn[3];
        for (int i = 0; i < 3; ++i) {
            turn[i] = paper.last_turn[i] + static_cast<int>(static_cast<std::int16_t>(paper.turn[i] - paper.last_turn[i]) * part);
        }
        Mtx at = multiply(multiply(base, translation(lerp(paper.last_pos, paper.pos, part))), paper_turn(turn));
        scale(at, {paper.size, paper.size, paper.size});
        const float fade = paper.steps < 12 ? paper.steps / 12.0f : 1.0f;
        add_model(scene, first < 0 ? -1 : first + paper.model, at, {1, 1, 1, fade}, fade < 1 ? Sort::all : Sort::translucent);
    }
}

void load_commend_view(CommendView& view, const Disc& disc2, Renderer& renderer) {
    if (view.tried) {
        return;
    }
    view.tried = true;
    std::vector<std::uint8_t> gma, tpl;
    ModelSet set;
    std::string error;
    if (disc_read(disc2, "init/commend.gma", gma, error) && disc_read(disc2, "init/commend.tpl", tpl, error) &&
        load_gma(gma, tpl, set, error, 2)) {
        view.first = renderer_upload_models(renderer, set);
        view.count = static_cast<int>(set.models.size());
        for (const Model& model : set.models) {
            view.centres.push_back(model.centre);
        }
    } else {
        SDL_Log("commend: %s", error.c_str());
    }
    ModelSet common;
    if (disc_read(disc2, "init/common.gma", gma, error) && disc_read(disc2, "init/common.tpl", tpl, error) &&
        load_gma(gma, tpl, common, error, 2) && common.models.size() > 103) {
        std::vector<Model> some;
        for (const int index : common_models) {
            some.push_back(common.models[static_cast<std::size_t>(index)]);
        }
        view.common = renderer_upload_models(renderer, just_models(common, some));
        view.glass_shine = renderer_model_texture(renderer, view.common + common_shine, 0);
        view.glass_bend = renderer_model_texture(renderer, view.common + common_bend, 0);
    }
    for (int chara = 0; chara < 4; ++chara) {
        load_ape_character(view.characters[static_cast<std::size_t>(chara)], disc2, renderer, chara, commend_scene,
                           ape_detail, false);
    }
}

void step_commend_view(CommendView& view, const World& world, const MotionSet& motions1) {
    view.voices.clear();
    step_commend_fireworks(view.fireworks, world);
    const Commend& commend = world.commend;
    if (!commend_shown(world)) {
        view.up = false;
        view.papers.clear();
        return;
    }
    // game 1's: its own monkeys
    view.voices1 = (commend.flags & commend_game_one) != 0;
    if (view.voices1) {
        const bool fresh = !view.up;
        if (fresh) {
            view.up = true;
            view.luck = world.tick | 1;
            view.papers.clear();
        }
        view.ticks += 1;
        step_commend1_apes(view, motions1, commend, fresh);
        step_commend_papers(view, commend);
        return;
    }
    // a new ceremony: its apes from the start
    if (!view.up) {
        view.up = true;
        view.luck = world.tick | 1;
        view.papers.clear();
        for (int i = 0; i < commend_slots; ++i) {
            Ape& ape = view.apes[static_cast<std::size_t>(i)];
            ape = {};
            view.step[static_cast<std::size_t>(i)] = 0;
            view.dizzy[static_cast<std::size_t>(i)] = false;
            const ApeCharacter& files = view.characters[static_cast<std::size_t>(commend.chara[i] & 3)];
            if (commend.chara[i] >= 0 && files.first >= 0) {
                start_ape(ape, files, commend.shirt[i] % 4);
            }
        }
    }
    view.ticks += 1;
    for (int i = 0; i < commend_slots; ++i) {
        Ape& ape = view.apes[static_cast<std::size_t>(i)];
        const ApeCharacter& files = view.characters[static_cast<std::size_t>(commend.chara[i] & 3)];
        if (commend.chara[i] < 0 || files.first < 0) {
            continue;
        }
        if (!ape.used) { // its files came after the ceremony began
            start_ape(ape, files, commend.shirt[i] % 4);
            view.step[static_cast<std::size_t>(i)] = 0;
        }
        step_ape_part(view, commend, i);
        view.last_frame[static_cast<std::size_t>(i)] = ape_frame(ape);
        ape.pos = commend_spot(commend, i);
        step_ape(ape, view.characters[static_cast<std::size_t>(commend.chara[i] & 3)]);
    }
    step_commend_papers(view, commend);
}

// decomp2: camera_func_71: up from below each podium's ape in turn, the winner's first, then back
// from them all; Bowling 2's (bowl_camera_results) half a unit further back while it visits, and a
// unit further after
static Vec3 camera_eye(const Commend& commend, int timer, bool bowling) {
    const int visits = commend_visits(commend);
    timer = std::max(timer, 0);
    if (timer < visits * commend_visit_steps) {
        const int visit = timer / commend_visit_steps;
        const int into = timer - visit * commend_visit_steps;
        static constexpr int order[4] = {1, 0, 2, 3};
        const Vec3 spot = commend_spot(commend, visits > 2 ? order[visit & 3] : visit);
        const float z = bowling ? static_cast<float>((spot.z - 1.2) - 0.5) : static_cast<float>(spot.z - 1.2);
        if (into >= 204) {
            return {spot.x, static_cast<float>(spot.y + 0.3), z};
        }
        float t = static_cast<float>(into) / 204.0f;
        t = static_cast<float>((3.0 - 2.0 * t) * (t * t));
        return {spot.x, static_cast<float>(t * 0.3 + (spot.y - (0.75 * spot.y) * (1.0 - t))),
                bowling ? z : static_cast<float>(spot.z - 1.2 * (1.0 - t) - 1.2 * t)};
    }
    const Vec3 middle = commend_middle(commend);
    const Vec3 look = {middle.x, static_cast<float>(middle.y + 0.7), middle.z};
    const int into = timer - visits * commend_visit_steps;
    float t = into < 8 ? static_cast<float>(into) / 8.0f : 1.0f;
    t = 1 - (1 - t) * (1 - t);
    if (bowling) {
        return {look.x, look.y, static_cast<float>((look.z - 2.0) - 3.0 * t)};
    }
    return {look.x, look.y, static_cast<float>(look.z - (1.0 - t) - 3.0 * t)};
}

Mtx commend_camera(const CommendView& view, const World& last, const World& world, float part) {
    const Commend& now = world.commend;
    const Commend& was = (last.commend.flags & commend_up) ? last.commend : now;
    const bool bowling = world.screen == Screen::bowling;
    const Vec3 eye = lerp(camera_eye(was, was.camera - 1, bowling), camera_eye(now, now.camera - 1, bowling), part);
    Mtx m = commend_podiums(now);
    translate(m, eye);
    rotate_y(m, -0x8000);
    // decomp2: bowl_camera_results: tilted up to the fireworks' faces
    rotate_x(m, to_int(commend_fireworks_tilt(view.fireworks, part)));
    return inverse(m);
}

void draw_commend(const CommendView& view, const World& last, const World& world, float part, Scene& scene) {
    const Commend& commend = world.commend;
    const Mtx base = commend_podiums(commend);
    // the floor under it all, and the podiums by rank (one long one for a row)
    Mtx m = base;
    rotate_y(m, -0x8000);
    if (commend.flags & commend_eight) {
        Mtx a = m, b = m;
        translate(a, {1.9f, 0, 0});
        translate(b, {-2.1f, 0, 0});
        add_model(scene, set_model(view, floor_model), a);
        add_model(scene, set_model(view, floor_model), b);
    } else {
        add_model(scene, set_model(view, floor_model), m);
    }
    if (commend.flags & commend_lineup) {
        translate(m, {0.5f, (commend.flags & commend_raised) ? 0.5f : 0.0f, 0});
        add_model(scene, set_model(view, row_model), m);
        add_model(scene, set_model(view, podium_models[0]), m);
    } else {
        for (int i = 0; i < commend.count; ++i) {
            Mtx at = multiply(base, translation(commend_spot(commend, i)));
            rotate_y(at, -0x8000);
            add_model(scene, set_model(view, base_model), at);
            const int rank = commend.rank[i];
            if (rank < 5) {
                int model = podium_models[rank];
                if ((commend.count == 2 && rank == 0 && !(commend.flags & commend_all_first)) ||
                    (rank == 0 && (commend.flags & commend_lone))) {
                    model = winner_podium;
                }
                add_model(scene, set_model(view, model), at);
            }
        }
        if (commend.flags & commend_extra) {
            Mtx at = multiply(base, translation(commend_spot(commend, 4)));
            rotate_y(at, -0x8000);
            add_model(scene, set_model(view, base_model), at);
            add_model(scene, set_model(view, winner_podium), at);
        }
    }
    // the apes, their shadows and the winners' prizes
    for (int i = 0; i < commend_slots; ++i) {
        const Ape& ape = view.apes[static_cast<std::size_t>(i)];
        if (commend.chara[i] < 0 || !ape.used) {
            continue;
        }
        const int chara = commend.chara[i] & 3;
        const ApeCharacter& files = view.characters[static_cast<std::size_t>(chara)];
        const Vec3 spot = commend_spot(commend, i);
        const Mtx place = multiply(base, translation(spot));
        draw_ape(ape, files, place, part, scene);
        // decomp2: g_something_with_drawing_apes: the shadow, smaller as the hips rise
        const Mtx hips = ape_bone_place(ape, place, 0, part);
        const Vec3 local = inverse_point(place, {hips.m[0][3], hips.m[1][3], hips.m[2][3]});
        float size = shadow_sizes[chara];
        if (local.y <= 9 * size) {
            if (local.y > size) {
                size *= 1 - (local.y - size) / (8 * size);
            }
            Mtx shadow = multiply(place, translation({local.x, 0, local.z}));
            rotate_x(shadow, 0x4000);
            scale(shadow, {0.95f * size, 0.95f * size, 0.95f * size});
            add_model(scene, common_model(view, common_shadow), shadow, {0.25f, 0.25f, 0.25f, 0.25f}, Sort::all);
            scene.models.back().depth_write = false;
        }
        // decomp2: effect_piyo_draw: two stars circling over the head, facing the camera
        if (view.dizzy[static_cast<std::size_t>(i)]) {
            const Vec3 head = transform_point(ape_bone_place(ape, place, 3, part), {0, 0, 0.15f});
            Mtx circle = translation(head);
            rotate_y(circle, static_cast<int>((static_cast<float>(view.ticks) + part) * 1024));
            for (const float side : {0.2f, -0.2f}) {
                Mtx star = inverse(scene.camera);
                const Vec3 at = transform_point(circle, {0, 0.35f, side});
                star.m[0][3] = at.x;
                star.m[1][3] = at.y;
                star.m[2][3] = at.z;
                scale(star, {0.005f, 0.005f, 0.005f});
                add_model(scene, common_model(view, common_star), star);
            }
        }
        if (commend.pose[i] != 0) {
            continue;
        }
        // decomp2: g_something_with_rotation_not_aiai: AiAi holds it overhead from frame 150 of the
        // cheer; the others' on their motions' keys
        const float frame = ape_frame(ape);
        if (chara == 0 && ((ape.now_sub == 1 && frame > 150.5f) || ape.now_sub == 2)) {
            Mtx prize = ape_bone_place(ape, place, 3, part);
            scale(prize, {0.105f, 0.105f, 0.105f});
            translate(prize, {-0.4235f, 0.0f, 5.9531f});
            rotate_z(prize, -0x1136);
            rotate_y(prize, -0x82FD);
            rotate_x(prize, 0x3E86);
            add_model(scene, set_model(view, prize_model), prize);
            continue;
        }
        Mtx prize = ape_bone_place(ape, place, -1, part);
        const int motion = std::clamp(ape.now_sub, 0, 2);
        const float seconds = (frame - 1) / 30.0f;
        float keys[6] = {0, 0, 0, 0, 0, 0};
        bool any = false;
        for (int k = 0; k < 6; ++k) {
            any = commend_prop_keys(chara, motion, k, seconds, keys[k]) || any;
        }
        if (any) {
            translate(prize, {keys[3] / 10, keys[4] / 10, keys[5] / 10});
            rotate_z(prize, static_cast<std::int16_t>(to_int(182.04445f * keys[2])));
            rotate_y(prize, static_cast<std::int16_t>(to_int(182.04445f * keys[1])));
            rotate_x(prize, static_cast<std::int16_t>(to_int(182.04445f * keys[0])));
        } else {
            translate(prize, {0, 0, 0.1f});
            rotate_y(prize, 0x8000);
        }
        scale(prize, {0.1f, 0.1f, 0.1f});
        add_model(scene, set_model(view, prize_model), prize);
    }
    // whose each is: the player's tag, a computer's tinted by its colour
    if (commend.count >= 2 && !(commend.flags & commend_lineup)) {
        const int n = (commend.flags & commend_extra) ? 5 : commend.count;
        for (int i = 0; i < n; ++i) {
            if (commend.chara[i] < 0) {
                continue;
            }
            Mtx tag = multiply(base, translation(commend_spot(commend, i) + Vec3{0.3f, -0.125f, -0.4f}));
            rotate_y(tag, -0x8000);
            scale(tag, {0.25f, 0.25f, 0.25f});
            const int player = (commend.flags & commend_extra) ? commend.shirt[i] : commend.player[i];
            if (commend.com[i] || player > 3) {
                add_model(scene, common_model(view, common_tag_com), tag, ball_colours[player % 5]);
            } else {
                add_model(scene, common_model(view, player), tag);
            }
        }
    }
    draw_commend_papers(view, base, common_model(view, common_paper), part, scene);
    // the message, once the visits are over, in refracting glass letters. decomp2: fn_1_E41A8
    if (!commend_visits_done(commend) || commend.count <= 0 || static_cast<int>(scene.surfaces.size()) >= max_surfaces) {
        return;
    }
    const float turn = interpolate(letter_turn, std::fmod(static_cast<float>(view.ticks) + part, 200.0f));
    const int surface = static_cast<int>(scene.surfaces.size());
    Surface& glass = scene.surfaces.emplace_back();
    glass.kind = SurfaceKind::refract;
    glass.pictures[0] = screen_copy;
    glass.pictures[1] = view.glass_bend;
    glass.pictures[2] = view.glass_shine;
    glass.layers[0][0] = commend.colour[0] / 255.0f;
    glass.layers[0][1] = commend.colour[1] / 255.0f;
    glass.layers[0][2] = commend.colour[2] / 255.0f;
    glass.layers[0][3] = (commend.flags & commend_coloured) ? 1.0f : 0.0f;
    // its light turns about the camera's z, a turn in 128 frames
    Mtx light = identity();
    rotate_z(light, -(view.ticks << 9));
    rotate_x(light, 0x1C00);
    glass.light = transform_vector(inverse(scene.camera), transform_vector(light, {0, 0, -1}));
    const auto write = [&](int message) {
        const MessageLook& look = messages[message];
        const int length = static_cast<int>(std::string_view(look.text).size());
        Vec3 middle = commend_middle(commend);
        middle.y += look.y;
        for (int i = 0; i < length; ++i) {
            const char c = look.text[i];
            const int index = c - '0';
            if (c == ' ' || index < 0 || index >= static_cast<int>(sizeof(letter_models))) {
                continue;
            }
            const int model = letter_models[index];
            const Vec3 centre = model < static_cast<int>(view.centres.size()) ? view.centres[static_cast<std::size_t>(model)] : Vec3{};
            Mtx at = multiply(base, translation(middle));
            scale(at, {look.size, look.size, look.size});
            translate(at, {static_cast<float>(1.14 * (0.5 * (length - 1)) - 1.14 * i), 0, 0});
            rotate_y(at, -0x8000);
            translate(at, centre);
            rotate_y(at, static_cast<std::int16_t>(to_int(182.04445f * turn)));
            translate(at, -centre);
            add_model(scene, set_model(view, model), at);
            scene.models.back().surface = surface;
        }
    };
    write(commend.message);
    if (messages[commend.message].congratulations_above) {
        write(commend_congratulations_above);
    }
    draw_commend_fireworks(view.fireworks, common_model(view, common_spark), part, scene);
    (void)last;
}
