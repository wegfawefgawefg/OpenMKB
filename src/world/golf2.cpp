// Monkey Golf 2's clubs and shots: fifteen clubs that loft the ball, the caddie's pick by the
// distance and the lie, the lie's cut of the power, and the ball's flight. The turns, the gauge,
// the card and the cameras are game 1's. decomp2: golf2_mode.c (golf_main, golf_pick_club),
// mini_golf_3.c (golf_ball_kinematics)
#include "world/golf.hpp"

#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/world.hpp"

#include "math/mtx.hpp"
#include "world/race.hpp"

#include <algorithm>
#include <cmath>

static constexpr int golf_scale = 4;                // decomp2: golfScale
static constexpr float yard = 0.914f;              // golf_cup_dist's units
static constexpr float rising_drag = 0.995f;       // in the air
static constexpr float falling_drag = 0.998f;

// decomp2: holePar
int hole_par(const Golf& golf, int hole) {
    static constexpr int pars[golf_holes] = {4, 4, 5, 3, 4, 4, 5, 3, 4, 5, 4, 3, 4, 4, 4, 3, 4, 5};
    return golf.game == Game::two ? pars[std::clamp(hole, 0, golf_holes - 1)] : golf_par;
}

int club_count(const Golf& golf) {
    return golf.game == Game::two ? golf_clubs2 : golf_clubs;
}

const char* club_name2(int club) {
    static constexpr const char* names[golf_clubs2] = {"1W", "3W", "5W", "2I", "3I", "4I", "5I", "6I",
                                                       "7I", "8I", "9I", "PW", "PT", "PT", "PT"};
    return names[std::clamp(club, 0, golf_clubs2 - 1)];
}

// fairway 0, rough 1, bunker 2, green 3, from the ground under the ball. decomp2: CHECK_LIE
int lie_of(const World& world, const Stage& stage, Vec3 at) {
    const FloorHit floor = find_floor(world, stage, at);
    if (!floor.hit) {
        return 0;
    }
    return (floor.flags & 2) != 0 ? 3 : (floor.flags & 4) != 0 ? 1 : (floor.flags & 8) != 0 ? 2 : 0;
}

bool putter2(int club) {
    return club >= 12;
}

// decomp2: accuracyTable (the putters' row is empty: they always go straight)
float accuracy2(int club, int lie) {
    static constexpr float table[12][3] = {
        {0.07f, 0.05f, 0.04f},  {0.08f, 0.06f, 0.045f}, {0.09f, 0.07f, 0.045f}, {0.1f, 0.08f, 0.05f},
        {0.11f, 0.085f, 0.05f}, {0.12f, 0.09f, 0.05f},  {0.13f, 0.095f, 0.06f}, {0.14f, 0.1f, 0.06f},
        {0.15f, 0.105f, 0.07f}, {0.16f, 0.11f, 0.09f},  {0.18f, 0.14f, 0.12f},  {0.2f, 0.17f, 0.15f},
    };
    if (club < 0 || club >= 12 || lie == 3) {
        return 0;
    }
    return table[club][std::clamp(lie, 0, 2)];
}

void new_wind2(World& world) {
    Golf& golf = world.golf;
    golf.wind_angle = static_cast<std::int32_t>(65536.0f * (static_cast<float>(race_random(world)) / 32767.0f) - 32768.0f);
    golf.wind_speed = static_cast<float>(race_random(world) % 600) / 60.0f;
}

// decomp2: golf_pick_club
int caddie_club(const World& world, const Stage& stage, int player) {
    const float dist = cup_distance(world, player) / yard / golf_scale;
    if (lie_of(world, stage, world.balls[player].pos) == 3) {
        return dist > 30 ? 12 : dist > 10 ? 13 : 14;
    }
    static constexpr float reach[11] = {250, 225, 210, 195, 180, 165, 155, 145, 135, 120, 105};
    for (int club = 0; club < 11; ++club) {
        if (dist > reach[club]) {
            return club;
        }
    }
    return 11;
}

static constexpr float club_powers[golf_clubs2] = {2.2f, 2.0f, 1.9f, 1.8f, 1.7f, 1.6f, 1.5f, 1.4f,
                                                 1.3f, 1.2f, 1.1f, 0.9f, 0.5f, 0.3f, 0.15f};
// launch angle per club. decomp2: clubAngles
static constexpr Angle club_angles[golf_clubs2] = {0x937, 0xA65, 0xB9B, 0xC95, 0xD89, 0xE14, 0xEE9, 0x1048,
                                                   0x12B8, 0x1554, 0x1968, 0x1F6E, 0, 0, 0};
static constexpr float lie_factor[4] = {1.0f, 0.9f, 0.7f, 1.0f};

// decomp2: golf_main (GOLF_STATE_LAUNCH): lieFactor x golfScale x clubPowerTable x power
float shot_speed2(const Golfer& golfer) {
    return golf_scale * club_powers[std::clamp<int>(golfer.club, 0, golf_clubs2 - 1)] * golfer.set_power;
}

static Vec3 launch_velocity(Angle yaw, int club, float speed) {
    const Angle pitch = club_angles[club];
    const float flat = speed * sine(static_cast<Angle>(pitch + 0x4000));
    return {flat * -sine(yaw), speed * sine(pitch), flat * -sine(static_cast<Angle>(yaw + 0x4000))};
}

static bool perfect(const Golfer& golfer) {
    return golfer.error == 0.0f && golfer.set_power == 1.0f;
}

// decomp2: golf_main GOLF_STATE_LAUNCH: a miss bends the aim and cuts the power
void launch_ball2(World& world, const Stage& stage, int player) {
    Golfer& golfer = world.golf.golfers[player];
    Ball& ball = world.balls[player];
    const int club = std::clamp<int>(golfer.club, 0, golf_clubs2 - 1);
    const int lie = lie_of(world, stage, ball.pos);
    golfer.lie = static_cast<std::uint8_t>(lie);
    golfer.nice = 0;
    if (!putter2(club) && lie != 3 && !perfect(golfer)) {
        const float miss = std::fabs(golfer.error);
        if (miss < accuracy2(club, lie) / 2.0f) {
            golfer.curve_x += golfer.error;
        } else if (miss > 0.15f) {
            golfer.error = std::min(golfer.error, 0.2f);
            golfer.curve_x -= 2.0f * golfer.error;
            golfer.set_power *= static_cast<float>(0.35 + (0.25 - std::fabs(golfer.error)));
        } else {
            golfer.curve_x -= golfer.error;
            golfer.set_power *= static_cast<float>(0.65 + (0.15 - miss));
        }
    }
    float speed = lie_factor[lie] * (golf_scale * (club_powers[club] * std::fabs(golfer.set_power)));
    if (perfect(golfer)) {
        speed = static_cast<float>(speed * 1.1);
        golfer.nice = 1;
    }
    golfer.shot = speed;
    ball.vel = launch_velocity(golfer.yaw, club, speed);
    ball.steps = 61;
    golfer.run_steps = 0;
    golfer.still_steps = 0;
    golfer.side = static_cast<std::uint8_t>(race_random(world) & 1);
    if (golfer.nice) {
        add_golf_cue(world, GolfCue::nice, player);
    }
}

// decomp2: golf_main GOLF_STATE_GAUGE, a 160-step triangle with two presses
bool step_gauge2(World& world, int player, bool for_them) {
    Golfer& golfer = world.golf.golfers[player];
    const Player& who = world.players[player];
    const PadInput& in = who.input;
    const bool press = (in.held & ~who.last_input.held & button_a) != 0 && golfer.state_steps > 1;
    const int club = golfer.club;
    // the stick curves the shot
    if (putter2(club)) {
        golfer.curve_x = 0;
        golfer.curve_y = -0.3f;
    } else {
        float x = static_cast<float>(-in.stick_x) / 60.0f;
        float y = static_cast<float>(in.stick_y) / 60.0f;
        const float len = square_root(x * x + y * y);
        if (len > 1.0f) {
            x /= len;
            y /= len;
        }
        golfer.curve_x = len > 1e-7f ? x * 0.3f : 0;
        golfer.curve_y = len > 1e-7f ? y * 0.3f : 0;
    }
    const int t = golfer.state_steps % 160;
    const float gauge = t > 80 ? static_cast<float>(160 - t) / 80.0f : static_cast<float>(t) / 80.0f;
    golfer.power = gauge;
    const bool first = golfer.set_power == 0.0f;
    if (golfer.state_steps > 0 && t == 0) {
        if (first) { // round and nothing pressed: back to aiming
            golfer.curve_x = 0;
            golfer.curve_y = 0;
            add_golf_cue(world, GolfCue::back, player);
            return false;
        }
        golfer.error = -0.2f;
        return true;
    }
    if (first && (press || (for_them && gauge >= 0.6f))) {
        float power = (gauge - 0.2f) / 0.8f;
        if (power == 1.0f && putter2(club)) {
            power = 0.999f;
        }
        if (std::fabs(power) < 1.1920929e-7f) {
            power = 0.01f;
        }
        golfer.set_power = power;
        add_golf_cue(world, power == 1.0f ? GolfCue::full : GolfCue::press, player);
        if (putter2(club) || golfer.lie == 3) {
            golfer.error = 0;
            return true;
        }
        return false;
    }
    if (!first && (press || (for_them && t > 80 && gauge <= 0.2f))) {
        golfer.error = (gauge - 0.2f) / 0.8f;
        add_golf_cue(world, golfer.error == 0.0f ? GolfCue::full : GolfCue::press, player);
        return true;
    }
    return false;
}

// (1 - c^2)^15: the 30th power of how steeply the ball meets the ground, sin(acos c)
static float steepness(Vec3 normal, Vec3 vel) {
    const float c = dot_normalized(normal, vel);
    float s = 1.0f - c * c;
    float t = 1.0f;
    for (int i = 0; i < 15; ++i) {
        t *= s;
    }
    return t;
}

// decomp2: golf_ball_kinematics, after the collision
void move_ball2(World& world, const Stage& stage, int player, bool on_ground) {
    Golfer& golfer = world.golf.golfers[player];
    Ball& ball = world.balls[player];
    const bool putting = putter2(golfer.club);
    if (!on_ground) {
        const float drag = ball.vel.y > 0 ? rising_drag : falling_drag;
        ball.vel = ball.vel * drag;
        if (ball.vel.y > 0) {
            ball.vel.x *= 0.995f;
            ball.vel.y *= 1.0001f;
            ball.vel.z *= 0.995f;
        }
        if (golfer.curve_y != 0.0f) {
            float speed = length(ball.vel);
            ball.vel.x *= static_cast<float>(1.0 + 0.003 * golfer.curve_y);
            ball.vel.y *= static_cast<float>(1.0 - 0.01 * golfer.curve_y);
            ball.vel.z *= static_cast<float>(1.0 + 0.003 * golfer.curve_y);
            const float now = length(ball.vel);
            speed = now > 0 ? static_cast<float>(speed / now * 0.9995) : 0;
            ball.vel = ball.vel * speed;
        }
        Mtx turn = identity();
        rotate_y(turn, to_int(128.0f * -golfer.curve_x));
        ball.vel = transform_vector(turn, ball.vel);
        golfer.curve_x *= 0.995f;
        golfer.curve_y *= 0.995f;
        if (!putting) {
            const Golf& golf = world.golf;
            ball.vel.x -= static_cast<float>(golf.wind_speed * sine(golf.wind_angle) / 6000.0);
            ball.vel.z -= static_cast<float>(golf.wind_speed * cosine(golf.wind_angle) / 6000.0);
        }
        return;
    }
    // on the ground: the lie's friction
    const float speed = length(ball.vel);
    const FloorHit floor = find_floor(world, stage, ball.pos);
    if (!floor.hit || !(speed > 1e-7f)) {
        return;
    }
    const Vec3 cup = world.golf.cup;
    if ((floor.flags & 2) != 0) {
        if (speed <= 0.01f) {
            return;
        }
        Vec3 to_cup = cup - ball.pos;
        const float dist = normalize(to_cup);
        Vec3 way = ball.vel;
        normalize(way);
        // a ball rolling at the cup is pulled into line
        if (dist < 30.0f && dist > 5.0f && dot(to_cup, way) > 0.985f) {
            way = way + (to_cup - way) * 0.03f;
            normalize(way);
        }
        ball.vel = putting ? Vec3{way.x * speed, static_cast<float>(way.y * (0.99 * speed)), way.z * speed}
                           : Vec3{static_cast<float>(way.x * (0.99 * speed)), static_cast<float>(way.y * (0.9 * speed)),
                                  static_cast<float>(way.z * (0.99 * speed))};
        return;
    }
    const float t = steepness(floor.normal, ball.vel);
    if ((floor.flags & 4) != 0) {
        ball.vel = ball.vel * static_cast<float>(0.5 + 0.46 * t);
    } else if ((floor.flags & 8) != 0) {
        ball.vel = ball.vel * static_cast<float>(0.93 * t);
    } else if (distance(ball.pos, cup) > 3.0f) {
        ball.vel = ball.vel * static_cast<float>(0.59 + 0.38 * t);
    }
}

// decomp2: golf_ball_fly, the preview's flight
static void fly_preview(Vec3& pos, Vec3& vel) {
    vel.y -= ball_gravity2;
    pos = pos + vel;
    vel = vel * (vel.y > 0 ? rising_drag : falling_drag);
    if (vel.y > 0) {
        vel.x *= 0.995f;
        vel.y *= 1.0001f;
        vel.z *= 0.995f;
    }
}

int trace_shot2(const World& world, const Stage& stage, int player, std::array<Vec3, golf_path_points>& path) {
    const Golfer& golfer = world.golf.golfers[player];
    const int club = std::clamp<int>(golfer.club, 0, golf_clubs2 - 1);
    if (putter2(club)) {
        return 0;
    }
    Vec3 pos = world.balls[player].pos;
    const int lie = lie_of(world, stage, pos);
    Vec3 vel = launch_velocity(golfer.yaw, club, golf_scale * club_powers[club] * lie_factor[lie]);
    int count = 0;
    for (int step = 1; step <= 2000; ++step) {
        fly_preview(pos, vel);
        if (step % 4 != 0) {
            continue;
        }
        if (vel.y < 0) {
            const FloorHit floor = find_floor(world, stage, pos + Vec3{0, 1.0f, 0});
            if (floor.hit && pos.y - floor.pos.y < 0.5f) {
                path[static_cast<std::size_t>(std::min(count, golf_path_points - 1))] = floor.pos;
                return std::min(count + 1, golf_path_points);
            }
            if (!floor.hit && pos.y < world.balls[player].pos.y - 60.0f) {
                return count;
            }
        }
        if (count < golf_path_points) {
            path[static_cast<std::size_t>(count++)] = pos;
        }
    }
    return count;
}

// decomp2: golf_main GOLF_STATE_HOLE_TALLY: fewer strokes wins the hole; it is over when the lead
// is more than the holes left
bool tally_match2(World& world) {
    Golf& golf = world.golf;
    std::array<int, max_players> two{};
    int count = 0;
    for (int i = 0; i < max_players && count < 2; ++i) {
        if (golf.golfers[i].in || golf.golfers[i].strokes[golf.hole] != 0) {
            two[static_cast<std::size_t>(count++)] = i;
        }
    }
    if (count < 2) {
        return false;
    }
    const int a = golf.golfers[two[0]].strokes[golf.hole];
    const int b = golf.golfers[two[1]].strokes[golf.hole];
    if (a != b) {
        golf.holes_won[static_cast<std::size_t>(a < b ? two[0] : two[1])] += 1;
    }
    const int lead = std::abs(golf.holes_won[two[0]] - golf.holes_won[two[1]]);
    if (lead > golf.last_hole - golf.hole) {
        golf.match_over = golf.hole;
        return true;
    }
    return false;
}

float hud_distance2(const World& world, int player, bool& feet) {
    const Golf& golf = world.golf;
    const Golfer& golfer = golf.golfers[player];
    feet = golfer.lie == 3;
    const float unit = feet ? 0.3048f : 1.0f;
    return cup_distance(world, player) / yard / golf_scale / unit;
}

float hud_height2(const World& world, int player, bool feet) {
    if (cup_distance(world, player) < 2.0f) {
        return 0;
    }
    const float unit = feet ? 0.3048f : yard;
    return static_cast<float>((world.balls[player].pos.y - 0.5 - (1.0 + world.golf.cup.y)) / golf_scale / unit);
}
