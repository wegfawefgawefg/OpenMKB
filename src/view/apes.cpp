// Game 2's monkeys in game 2's balls: a character's files once a scene, an ape a ball, stepped with
// the world and drawn with what it holds (the oar, the bat, the racket).
#include "view/apes.hpp"

#include "disc/disc.hpp"
#include "formats/model.hpp"
#include "formats/motion.hpp"
#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/boat_view.hpp"
#include "view/monkeys.hpp"

#include <algorithm>

#include <SDL3/SDL_log.h>

#include <algorithm>

static constexpr int ape_detail = 2; // the "l" models, as the originals' party games
static constexpr int right_hand = 12;

int ball_ape_scene(const World& world) {
    switch (world.screen) {
    case Screen::boat:
        return 18; // "boat"
    case Screen::baseball:
        return 22; // "bball"
    case Screen::tennis:
        return 20; // "tennis"
    case Screen::stage:
        return world.started_game == Game::two ? 1 : 0; // "main"
    case Screen::race:
        return world.race.game == Game::two ? 12 : 0; // "race"
    case Screen::fight:
        // decomp2: load_ape_gameplay: Fight has no set of its own (no ape/*_fgt.mal), so "main"
        return world.fight.game == Game::two ? 1 : 0;
    case Screen::target:
        return world.target.game == Game::two ? 14 : 0; // "pilot"
    case Screen::golf:
        return world.golf.game == Game::two ? 15 : 0; // "golf"
    case Screen::bowling:
        return world.bowling.game == Game::two ? 16 : 0; // "bowl"
    case Screen::dogfight:
        return 19; // "dogf"
    default:
        return 0;
    }
}

static int ball_chara(const World& world, int ball) {
    return world.players[world.balls[static_cast<std::size_t>(ball)].player % max_players].monkey % 4;
}

// a ball with a monkey in it: tennis's ball has none
static bool wants_ape(const World& world, int ball) {
    return world.balls[static_cast<std::size_t>(ball)].used && !(world.screen == Screen::tennis && ball >= tennis_most);
}

static int find_character(const BallApes& apes, int chara, int scene) {
    for (std::size_t i = 0; i < apes.characters.size(); ++i) {
        if (apes.characters[i].chara == chara && apes.characters[i].scene == scene) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// a named model of a party game's set, or -1
static ModelId load_named(SetsAhead& ahead, const Disc& disc, const char* file, const char* name,
                          Renderer& renderer) {
    ModelSet set;
    std::string error;
    const std::string base = file;
    if (!take_set(ahead, disc, base + ".gma", base + ".tpl", SetFormat::gma2, set, error)) {
        SDL_Log("apes: %s: %s", file, error.c_str());
        return -1;
    }
    int found = -1;
    for (std::size_t i = 0; i < set.models.size(); ++i) {
        if (set.models[i].name == name) {
            found = static_cast<int>(i);
        }
    }
    if (found < 0) {
        SDL_Log("apes: no %s in %s", name, file);
        return -1;
    }
    ModelSet one;
    one.textures = set.textures;
    one.models.push_back(set.models[static_cast<std::size_t>(found)]);
    return renderer_upload_models(renderer, one);
}

void load_ball_apes(BallApes& apes, SetsAhead& ahead, const Disc& disc2, Renderer& renderer, const World& world,
                    int most) {
    const int scene = ball_ape_scene(world);
    if (scene == 0) {
        return;
    }
    for (int i = 0; i < max_balls; ++i) {
        if (!wants_ape(world, i)) {
            continue;
        }
        const int chara = ball_chara(world, i);
        if (find_character(apes, chara, scene) >= 0) {
            continue;
        }
        if (most-- <= 0) {
            return;
        }
        ApeCharacter& files = apes.characters.emplace_back();
        const auto ahead = std::find(apes.reading_for.begin(), apes.reading_for.end(), std::array<int, 2>{chara, scene});
        if (ahead == apes.reading_for.end()) {
            load_ape_character(files, disc2, renderer, chara, scene, ape_detail, false);
            continue;
        }
        const std::size_t at = static_cast<std::size_t>(ahead - apes.reading_for.begin());
        ApeRead read = apes.reading[at].get();
        apes.reading.erase(apes.reading.begin() + static_cast<std::ptrdiff_t>(at));
        apes.reading_for.erase(ahead);
        files = std::move(read.files);
        if (read.okay) {
            upload_ape_character(files, read.set, renderer);
        }
    }
    // decomp2: fn_14_32FC's OAR; bb_obj.c's bat; tn_draw.c's rackets (the set's 6 to 9, by character)
    if (scene == 18 && apes.oar < 0 && most > 0) {
        apes.oar = load_named(ahead, disc2, "init/m_boa2", "OAR", renderer);
    }
}

static ApeRead read_ball_ape(const Disc& disc2, int chara, int scene) {
    ApeRead read;
    read.okay = read_ape_character(read.files, read.set, disc2, chara, scene, ape_detail, false);
    return read;
}

void read_ball_apes_ahead(BallApes& apes, const Disc& disc2, const World& world) {
    const int scene = ball_ape_scene(world);
    if (scene == 0) {
        return;
    }
    for (int i = 0; i < max_balls; ++i) {
        const int chara = ball_chara(world, i);
        const std::array<int, 2> key = {chara, scene};
        if (!wants_ape(world, i) || find_character(apes, chara, scene) >= 0 ||
            std::find(apes.reading_for.begin(), apes.reading_for.end(), key) != apes.reading_for.end()) {
            continue;
        }
        apes.reading_for.push_back(key);
        apes.reading.push_back(std::async(std::launch::async, read_ball_ape, std::cref(disc2), chara, scene));
    }
}

static Mtx oar_place(const Ape& ape, const Mtx& turn, Vec3 pos, float part);

// decomp2: fn_14_10B28 (at frame 23 of the finish's jump), fn_14_10CE4 (last or out: at once), then
// fn_14_A0E8's flight: it flies on, falls and runs out in a second
static void step_oar(OarFlight& oar, const Ape& ape, const World& world, int index, Vec3 offset) {
    const Boater& b = world.boat.boaters[static_cast<std::size_t>(index % max_players)];
    const Ball& ball = world.balls[static_cast<std::size_t>(index)];
    if (!b.finished && b.state != BoaterState::out) {
        oar = {};
        return;
    }
    if (oar.off) {
        oar.last_pos = oar.pos;
        if (oar.size > 0) {
            oar.pos = oar.pos + oar.vel;
            oar.vel.y -= ball_gravity;
            oar.vel = oar.vel * 0.995f; // AIR RESIST
            oar.size = std::max(oar.size - 1.0f / 60, 0.0f);
        }
        return;
    }
    static constexpr int boat = 18;
    const bool jumped = ape_in_state(ape, boat, 0) && ape.now_sub == 6 && ape_frame(ape) >= 23;
    const bool dropped = ape.ask_scene == 0 && ape.ask_state == 8;
    if (!jumped && !dropped) {
        return;
    }
    oar.off = true;
    oar.place = oar_place(ape, to_mtx(ape.facing), ball.pos + offset, 1);
    oar.pos = oar.last_pos = {oar.place.m[0][3], oar.place.m[1][3], oar.place.m[2][3]};
    oar.vel = jumped ? ball.vel * 0.1f + Vec3{0, 15 * ball_gravity, 0} : ball.vel;
    oar.size = 1;
}

void step_ball_apes(BallApes& apes, const World& world, const Stage* stage, const Monkeys& monkeys) {
    const int scene = ball_ape_scene(world);
    // the main game's apes look about (decomp2: ball.c's ape thread; the party games' own don't)
    const bool looking = stage && world.screen == Screen::stage && scene != 0;
    if (looking) {
        offer_ape_looks(apes, world, *stage, monkeys);
    }
    for (int i = 0; i < max_balls; ++i) {
        Ape& ape = apes.apes[static_cast<std::size_t>(i)];
        int& files = apes.files[static_cast<std::size_t>(i)];
        const Ball& ball = world.balls[static_cast<std::size_t>(i)];
        if (scene == 0 || !wants_ape(world, i)) {
            ape.used = false;
            files = -1;
            continue;
        }
        const int found = find_character(apes, ball_chara(world, i), scene);
        if (found < 0 || apes.characters[static_cast<std::size_t>(found)].first < 0) {
            ape.used = false;
            files = -1;
            continue;
        }
        const ApeCharacter& character = apes.characters[static_cast<std::size_t>(found)];
        const bool fresh = files != found || !ape.used;
        if (fresh) {
            start_ape(ape, character, ball.player % 4);
            files = found;
            apes.lift[static_cast<std::size_t>(i)] = 0.1f;
            apes.looks[static_cast<std::size_t>(i)] = {0, 0, -1};
            apes.look_rests[static_cast<std::size_t>(i)] = false;
        }
        // how it faced, before the pose turns it to this step's ball
        ape.last_facing = ape.facing;
        ape.teeter = apes.teeter[static_cast<std::size_t>(i)];
        pose_ball_ape(ape, character, world, i, apes.lift[static_cast<std::size_t>(i)]);
        // where it sits in its ball (the boat's lift); drawn from where the ball is drawn
        apes.last_offsets[static_cast<std::size_t>(i)] = apes.offsets[static_cast<std::size_t>(i)];
        apes.offsets[static_cast<std::size_t>(i)] = ape.pos - ball.pos;
        if (fresh) {
            ape.last_facing = ape.facing;
            apes.last_offsets[static_cast<std::size_t>(i)] = apes.offsets[static_cast<std::size_t>(i)];
        }
        step_ape(ape, character);
        if (looking) {
            turn_ape_head(apes, character, i);
        }
        if (world.screen == Screen::boat) {
            step_oar(apes.oars[static_cast<std::size_t>(i)], ape, world, i, apes.offsets[static_cast<std::size_t>(i)]);
        }
    }
}

bool ball_has_ape(const BallApes& apes, const World& world, int ball) {
    return ball_ape_scene(world) != 0 && world.balls[static_cast<std::size_t>(ball)].state != BallState::waiting &&
           apes.files[static_cast<std::size_t>(ball)] >= 0 &&
           apes.apes[static_cast<std::size_t>(ball)].used;
}

// decomp2: fn_14_A0E8: the oar in the right hand, by character
static Mtx oar_place(const Ape& ape, const Mtx& turn, Vec3 pos, float part) {
    static constexpr Vec3 offsets[4] = {{0.04f, 0.145f, -0.02f}, {0.04f, 0.145f, -0.02f},
                                        {0.04f, 0.12f, -0.02f}, {0.11f, 0.18f, 0}};
    static constexpr int turns[4][3] = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0x04FA, 0xE000, 0xFC72}};
    const int c = ape.chara & 3;
    // ape_bone_place goes down 0.12 after the turn; the original before it
    Mtx place = multiply(translation(pos - Vec3{0, 0.12f, 0}), turn);
    translate(place, {0, 0.12f, 0});
    Mtx m = ape_bone_place(ape, place, right_hand, part);
    translate(m, offsets[c]);
    rotate_z(m, turns[c][2]);
    rotate_y(m, turns[c][1]);
    rotate_x(m, turns[c][0]);
    return m;
}

bool boat_splash_place(const BallApes& apes, const World& world, int ball, Mtx& out) {
    if (ball < 0 || ball >= max_balls || !ball_has_ape(apes, world, ball) || apes.oars[static_cast<std::size_t>(ball)].off) {
        return false;
    }
    const Ape& ape = apes.apes[static_cast<std::size_t>(ball)];
    const Vec3 pos = world.balls[static_cast<std::size_t>(ball)].pos + apes.offsets[static_cast<std::size_t>(ball)];
    out = oar_place(ape, to_mtx(ape.facing), pos, 1);
    out.m[0][3] = pos.x;
    out.m[1][3] = pos.y;
    out.m[2][3] = pos.z;
    return true;
}

// decomp2: tn_anim.c (the racket's place in the right hand, by character)
static Mtx racket_place(const Ape& ape, const Mtx& place, float part) {
    static constexpr float downs[4] = {-0.12f, -0.12f, -0.12f, -0.1f};
    static constexpr Vec3 offsets[4] = {{0.06f, 0.01f, -0.04f}, {0.07f, 0, -0.045f}, {0.05f, 0, -0.045f},
                                        {0.09f, 0, -0.04f}};
    static constexpr int turns[4][3] = {{0x071C, 0, 0x38E3}, {0x071C, 0x0222, 0x38E3}, {0x1555, 0, 0x38E3},
                                        {0x001D, -0x00B6, 0x4000}};
    const int c = ape.chara & 3;
    Mtx at = place;
    translate(at, {0, 0.12f + downs[c], 0}); // ape_bone_place goes down 0.12 itself
    Mtx m = ape_bone_place(ape, at, right_hand, part);
    translate(m, offsets[c]);
    rotate_z(m, turns[c][2]);
    rotate_y(m, turns[c][1]);
    rotate_x(m, turns[c][0]);
    return m;
}

// decomp2: bb_bat_main, bb_bat_animate: on bone 2, where the batter's motion keys it; its last
// place kept through other states
static Mtx bat_place(const BallApes& apes, const Ape& ape, const World& world, const Mtx& place, float part) {
    static constexpr int bat_bone = 2;
    Mtx m = ape_bone_place(ape, place, bat_bone, part);
    if (apes.bat_keys == nullptr || !apes.bat_keys->ok) {
        return m;
    }
    const BatSide& side = apes.bat_keys->sides[static_cast<std::size_t>(ape.chara & 3)]
                                              [static_cast<std::size_t>(baseball_bat_side(world.baseball))];
    const int motion = ape_in_state(ape, 22, 1) ? ape.now_sub / 2 : 0;
    const float frame = ape_frame(ape) - ape.body.now.step * ape.body.speed * (1 - part);
    return multiply(m, bat_in_hand(side, motion, frame));
}

// decomp2: mini_golf_6.c's clubMtx (the address, backswing, downswing and follow through, by
// character) on the right hand, as golf_draw's DRAW_CLUB; m_golf.gma's wood, iron or putter
static Mtx club_place(const Ape& ape, const Golfer& golfer, const Mtx& place, float part) {
    static constexpr Vec3 offsets[4] = {{0.4f, 0.2f, -0.2f}, {0.4f, 0.2f, -0.2f}, {0.3f, -0.1f, -0.2f}, {0.9f, 0.2f, -0.2f}};
    static constexpr int swung[4][3] = {{-0x471C, -0x238E, -0x8000}, {-0x471C, -0x238E, -0x8000},
                                        {0, -0x38E3, 0x38E3}, {0x1C71, -0x5555, 0x1C71}}; // x, y, z
    const int c = ape.chara & 3;
    const bool putter = putter2(golfer.club);
    int x = -0x4000, y = -0x4000, z = -0x8000; // the address
    if (golfer.state == GolferState::wind_up || golfer.state == GolferState::power) {
        const int t = golfer.state == GolferState::wind_up ? std::min<int>(golfer.state_steps, 31) : 31;
        if (!putter) {
            x = -0x471C, y = -0x238E, z = -0x8000;
        } else if (t > 30) {
            x = -0x4000, y = 0, z = 0;
        } else if (t <= 16) {
            z = static_cast<int>(32768.0f * ((16 - t) / 16.0f) + 12743.0f * (t / 16.0f));
            y = static_cast<int>(-16384.0f * ((16 - t) / 16.0f) + -8192.0f * (t / 16.0f));
        } else {
            z = static_cast<int>(12743.0f * ((33 - t) / 17.0f));
            y = static_cast<int>(-8192.0f * ((33 - t) / 17.0f));
        }
    } else if (golfer.state == GolferState::swing) {
        x = swung[c][0], y = swung[c][1], z = swung[c][2];
    }
    Mtx m = ape_bone_place(ape, place, right_hand, part);
    scale(m, {0.1f, 0.1f, 0.1f});
    translate(m, offsets[c]);
    rotate_z(m, z);
    rotate_y(m, y);
    rotate_x(m, x);
    return m;
}

// the club is held while the ball is still: decomp2: golf_draw
static ModelId held_club(const BallApes& apes, const World& world, int ball) {
    static constexpr int clubs[golf_clubs2] = {0x25, 0x25, 0x25, 0x1A, 0x1A, 0x1A, 0x1A, 0x1A,
                                               0x1A, 0x1A, 0x1A, 0x1A, 0x1B, 0x1B, 0x1B};
    const Ball& b = world.balls[static_cast<std::size_t>(ball)];
    const Golfer& golfer = world.golf.golfers[static_cast<std::size_t>(b.player % max_players)];
    const GolferState s = golfer.state;
    const bool holding = s == GolferState::ready || s == GolferState::aim || s == GolferState::look ||
                         s == GolferState::wind_up || s == GolferState::power || s == GolferState::swing;
    if (apes.golf2 < 0 || world.golf.game != Game::two || !holding) {
        return -1;
    }
    return apes.golf2 + clubs[std::clamp<int>(golfer.club, 0, golf_clubs2 - 1)];
}

static void add_held(Scene& scene, ModelId model, const Mtx& m) {
    ModelDraw& draw = scene.models.emplace_back();
    draw.model = model;
    draw.transform = m;
    draw.sort = Sort::none;
    draw.colour = {1, 1, 1, 1};
}

void draw_ball_apes(const BallApes& apes, const World& last, const World& world, int player, float part, Scene& scene) {
    for (int i = 0; i < max_balls; ++i) {
        if (!ball_has_ape(apes, world, i)) {
            continue;
        }
        if (world.screen == Screen::boat && i < max_players && !boat_seen(world, player, i)) {
            continue;
        }
        if (world.screen == Screen::baseball && world.baseball.phase == BaseballPhase::wheel && i != baseball_batter) {
            continue; // the draw's monkey alone. decomp2: bb_lot_init
        }
        // a lane each, all in one place: only the one being watched
        if (world.screen == Screen::bowling && player >= 0 &&
            world.balls[static_cast<std::size_t>(i)].player != watched_bowler(world, player)) {
            continue;
        }
        const Ape& ape = apes.apes[static_cast<std::size_t>(i)];
        const ApeCharacter& files = apes.characters[static_cast<std::size_t>(apes.files[static_cast<std::size_t>(i)])];
        // where its ball is drawn, so the two never part whatever the frame rate or a held step
        const Mtx shell = ball_place(last.balls[static_cast<std::size_t>(i)], world.balls[static_cast<std::size_t>(i)], part);
        const Vec3 from = apes.last_offsets[static_cast<std::size_t>(i)];
        const Vec3 pos = Vec3{shell.m[0][3], shell.m[1][3], shell.m[2][3]} +
                         from + (apes.offsets[static_cast<std::size_t>(i)] - from) * part;
        Mtx turn = to_mtx(slerp(ape.last_facing, ape.facing, part));
        if (world.end == StageEnd::staff_roll2) {
            // the staff roll's monkey grows with its ball. decomp2: fn_2_1B788's modelScale
            const int who = world.balls[static_cast<std::size_t>(i)].player % max_players;
            const float was = last.roll2.players[who].scale, now = world.roll2.players[who].scale;
            const float size = std::max(was + (now - was) * part - 0.1f, 0.0f);
            scale(turn, {size, size, size});
        }
        draw_ape(ape, files, multiply(translation(pos), turn), part, scene);
        if (world.screen == Screen::boat && apes.oar >= 0) {
            // decomp2: fn_14_49FC: in the hands, smaller while the power-up grows the boat (splashScale)
            const Boater& now = world.boat.boaters[static_cast<std::size_t>(i % max_players)];
            const Boater& was = last.boat.boaters[static_cast<std::size_t>(i % max_players)];
            const OarFlight& oar = apes.oars[static_cast<std::size_t>(i)];
            Mtx m = oar_place(ape, turn, pos, part);
            float size = std::clamp((1 - (was.scale + (now.scale - was.scale) * part)) / 0.25f, 0.0f, 1.0f);
            if (oar.off) {
                m = oar.place;
                const Vec3 at = oar.last_pos + (oar.pos - oar.last_pos) * part;
                m.m[0][3] = at.x;
                m.m[1][3] = at.y;
                m.m[2][3] = at.z;
                size = oar.size;
            }
            if (size > 0 && !now.out) {
                scale(m, {size, size, size});
                add_held(scene, apes.oar, m);
            }
        }
        if (world.screen == Screen::baseball && i == baseball_batter && world.baseball.phase > BaseballPhase::wheel && apes.bat >= 0) {
            add_held(scene, apes.bat, bat_place(apes, ape, world, multiply(translation(pos), turn), part));
        }
        if (world.screen == Screen::golf) {
            if (const ModelId club = held_club(apes, world, i); club >= 0) {
                const Golfer& golfer = world.golf.golfers[static_cast<std::size_t>(world.balls[static_cast<std::size_t>(i)].player % max_players)];
                add_held(scene, club, club_place(ape, golfer, multiply(translation(pos), turn), part));
            }
        }
        if (world.screen == Screen::tennis && i < tennis_most && apes.rackets[ape.chara & 3] >= 0) {
            add_held(scene, apes.rackets[ape.chara & 3], racket_place(ape, multiply(translation(pos), turn), part));
        }
    }
}
