// Game 1's staff roll: each player's roll, step by step. decomp: credits_main and the parts of
// credits_draw that change things (the goal, the rise, the letters' and bananas' fading).
#include "world/staff_roll.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "world/ending_steps.hpp"
#include "world/name_entry.hpp"
#include "world/step.hpp"
#include "world/theatre.hpp"

#include <cstring>

static constexpr float edge = 9.35f;
static constexpr float letter_edge = 9.5f;

const RollLetterPlace* roll_page_places(int page, int& first, int& count) {
    const bool titles = page % 2 != 0;
    const int row = titles ? page - 1 : page + 35;
    if (page < 1 || page > roll_last_page) {
        first = count = 0;
        return roll_title;
    }
    first = roll_pages[row][0];
    count = roll_pages[row][1] - first;
    return titles ? roll_title : roll_names;
}

float next_roll_banana_z(float z) {
    z = static_cast<float>(z + 0.4);
    return z >= 65.0 ? 11.0f : z;
}

float roll_banana_z(int banana) {
    float z = 10.0f;
    for (int i = 0; i < banana; ++i) {
        z = next_roll_banana_z(z);
    }
    return z;
}

int roll_level(std::int32_t score) {
    for (int i = 0; i < 59; ++i) {
        if (score >= roll_levels[i]) {
            return i + 1;
        }
    }
    return 60;
}

// the original's u_play_sound_0 number: its id, and the loudness above the usual in bits 11 to 17
// bits 11-17 of the original's number are a signed volume on its 100 (0x3B003: 118, 10 quieter; 0x501F: 10
// louder): kept in the cue's bits 11-15, -16 to 15. decomp: sound.c PlayerAutoSurround
static void roll_sound(World& world, int player, int param) {
    int volume = param >> 11 & 0x7F;
    volume = volume > 63 ? volume - 128 : volume;
    volume = volume < -16 ? -16 : volume > 15 ? 15 : volume;
    add_cue(world, CueKind::sound, player, (volume & 0x1F) << 11 | (param & 0x7FF), {});
}

// decomp: credits_reset_title_letters, credits_reset_name_letters
static void reset_letters(World& world, RollPlayer& roll) {
    const bool titles = roll.page % 2 != 0;
    int first = 0, count = 0;
    const RollLetterPlace* places = roll_page_places(roll.page, first, count);
    for (int i = 0; i < roll_page_letters; ++i) {
        RollLetter& letter = roll.letters[i];
        letter = {};
        letter.fade = 256;
        if (i < count) {
            letter.height = places[first + i].height;
            const double after = (titles ? 15.0 : 25.0) + 80.0 * (roll.page - 1);
            letter.drop_at = static_cast<float>(static_cast<float>(ending_rand(world) % 30) + after);
        }
    }
}

// decomp: credits_place_bananas; one taken while fading keeps fading
static void place_bananas(World& world, RollPlayer& roll) {
    for (int i = 0; i < roll_bananas; ++i) {
        roll.banana_fade[i] = static_cast<std::int16_t>(roll.banana_fade[i] | 0x100);
        roll.banana_x[i] = static_cast<std::int8_t>(ending_rand(world) % 19 - 9);
    }
}

// decomp: credits_drop_title_letters, credits_drop_name_letters
static void drop_letters(RollPlayer& roll) {
    int first = 0, count = 0;
    const RollLetterPlace* places = roll_page_places(roll.page, first, count);
    for (int i = 0; i < count; ++i) {
        RollLetter& letter = roll.letters[i];
        letter.height += letter.fall;
        if (roll.roll >= letter.drop_at) {
            letter.state = roll_letter_falling;
        }
        if (letter.state != roll_letter_falling) {
            continue;
        }
        letter.fall = static_cast<float>(letter.fall - 0.01);
        if (letter.height < 0.0) {
            const float x = places[first + i].x;
            if (x <= letter_edge && x >= -letter_edge) {
                letter.height = 0;
            }
            letter.state = roll_letter_down;
        }
    }
}

// the bounce off a letter, worked on copies. decomp: credits_hit_title_letters, credits_hit_name_letters
struct Bounce {
    Vec3 at;
    float roll, speed, vel_x;
};

static void hit_letters(World& world, int player, RollPlayer& roll, Bounce& bounce) {
    int first = 0, count = 0;
    const RollLetterPlace* places = roll_page_places(roll.page, first, count);
    const int end = first + count;
    for (int n = first; n < end; ++n) {
        RollLetter& letter = roll.letters[n - first];
        const RollLetterPlace& place = places[n];
        if (letter.state != roll_letter_down || place.letter == '+' || letter.hits != 0 || letter.fade != 256 ||
            place.x > letter_edge || place.x < -letter_edge) {
            continue;
        }
        const float line = static_cast<float>(roll.roll - (15.0 + letter.drop_at + (0.59 + place.height)));
        const float dy = static_cast<float>(0.5 - bounce.at.y);
        const float dx = place.x - bounce.at.x;
        const float dz = line - bounce.at.z;
        if (square_root(dy * dy + dx * dx + dz * dz) >= 1.0) {
            continue;
        }
        const float speed = square_root(roll.speed * roll.speed + roll.vel_x * roll.vel_x);
        const Vec3 away = {bounce.at.x - place.x, 0, -(line - bounce.at.z)};
        const float len = length(away);
        bounce.roll = bounce.roll - (bounce.at.z - (line + away.z / len));
        bounce.at.x = static_cast<float>(place.x + 1.1 * away.x / len);
        bounce.at.z = static_cast<float>(line - 1.1 * away.z / len);
        bounce.speed = -speed * away.z / len;
        bounce.vel_x = speed * away.x / len;
        // SoundReq(8) is the table's row 8, the ball's bump (id 105): play_hit plays it from hit_speed.
        // Id 8 is the announcer's GOAL
        roll_sound(world, player, 0x17);
        letter.hits += 1;
        letter.fade = 255;
        roll.hit_timer = 20;
        roll.score -= 10;
        // the original's sparks loop reuses the letters' counter: the check goes on from the 7th
        n = first - 1 > 5 ? first - 1 : 5;
    }
}

// one turn of the rolling ball through (dx, dz) on the floor. decomp: credits_turn
static void turn_ball(Ball& ball, float dx, float dz) {
    const float angle = 20860.756f * square_root(dx * dx + dz * dz);
    const Vec3 axis = inverse_vector(ball.transform, {dz, 0, -dx});
    Mtx turned = multiply(ball.transform, to_mtx(quat_from_axis(axis, to_int(angle))));
    normalize_axes(turned);
    ball.transform = turned;
}

// decomp: credits_roll_ball, credits_update_ape's facing
static void roll_ball(RollPlayer& roll, Ball& ball) {
    ball.prev_transform = ball.transform;
    ball.prev_pos = ball.pos;
    if (!roll.goal) {
        if (roll.speed != 0.0f) {
            turn_ball(ball, 0, -roll.speed);
        }
        const float dx = roll.at.x - roll.last.x;
        const float dz = roll.at.z - roll.last.z;
        if (dx != 0.0 || dz != 0.0) {
            turn_ball(ball, dx, dz);
        }
    }
    ball.pos = roll.at;
    ball.transform.m[0][3] = roll.at.x;
    ball.transform.m[1][3] = roll.at.y;
    ball.transform.m[2][3] = roll.at.z;
    ball.vel = {roll.vel_x, 0, -roll.speed};
    ball.hit_speed = roll.hit_timer == 20 ? -1.0f : 0.0f;
    ball.state = roll.goal ? BallState::goal : BallState::play;
    ball.rising = roll.goal && roll.goal_steps >= 300 ? 1 : 0;
    ball.on_ground = roll.at.y <= 0.5f && roll.roll >= 0 ? 1 : 0;
}

// decomp: credits_main
static void step_roll(World& world, int player, RollPlayer& roll) {
    const Player& who = world.players[player];
    if (roll.goal) {
        roll.goal_steps = static_cast<std::uint16_t>(roll.goal_steps + 1);
    }
    if (roll.roll >= 0.0) {
        roll.control_on = 1;
    }
    const bool pressed = (who.input.held & ~who.last_input.held & button_a) != 0;
    if (roll.seen && pressed && !roll.skipped && roll.roll >= -60.0 && roll.roll <= 2880.0) {
        roll.skipped = 1;
        roll.roll = 4000;
    }
    if (roll.roll >= 0.0 && roll.roll <= 0.5) {
        roll.sound_on = 1;
    }
    if (roll.roll >= 80.0 * roll.page && roll.roll <= 2900.0 && roll.page < roll_last_page) {
        roll.page += 1;
        reset_letters(world, roll);
        place_bananas(world, roll);
    }
    drop_letters(roll);
    if (!roll.goal) {
        roll.roll += roll.speed;
        roll.scroll += roll.speed;
        roll.hit_timer -= 1;
        if (roll.scroll >= 10.0) {
            roll.scroll = 0;
        }
    }
    if (!roll.goal && roll.control_on) {
        const float stick = static_cast<float>(who.input.stick_x);
        roll.control += 1;
        if (stick < -60.0f) {
            roll.vel_x = static_cast<float>(roll.vel_x - 0.01);
        } else if (stick > 60.0f) {
            roll.vel_x = static_cast<float>(roll.vel_x + 0.01);
        } else {
            roll.vel_x += stick / 6000.0f;
        }
    }
    roll.vel_x = static_cast<float>(roll.vel_x * 0.98);
    roll.last = roll.at;
    roll.at.x += roll.vel_x;
    if (roll.speed < 0.0) {
        roll.speed = static_cast<float>(roll.speed * 0.95);
        if (roll.speed > -0.05) {
            roll.speed = 0.01f;
        }
    } else {
        if (roll.roll >= 2900.0) {
            roll.speed = static_cast<float>(roll.speed * 0.9);
            roll.vel_x = static_cast<float>(roll.vel_x * 0.8);
            if (roll.speed <= 0.01) {
                roll.speed = 0;
            }
        } else if (roll.speed <= 0.01) {
            roll.speed = 0.01f;
        }
        roll.speed = static_cast<float>(roll.speed * 1.08);
        if (roll.speed > 0.22) {
            roll.speed = 0.22f;
        }
    }
    if (-0.3 < roll.roll && !roll.started) {
        roll.started = 1;
        roll.speed = 0.01f;
    }
    if (roll.roll < 0.0) {
        roll.scroll = 0;
    }

    // the bananas
    bool took = false;
    float banana_z = roll_banana_z(0);
    for (int i = 0; i < roll_bananas; ++i, banana_z = next_roll_banana_z(banana_z)) {
        if (roll.banana_fade[i] != 256) {
            continue;
        }
        const float dx = static_cast<float>(roll.banana_x[i]) - roll.at.x;
        const float z = static_cast<float>(banana_z + 80.0 * (roll.page - 1));
        const float dz = (roll.roll - z) - roll.at.z;
        const float dy = 0.5f - roll.at.y;
        if (square_root(dz * dz + (dx * dx + dy * dy)) >= 1.0) {
            continue;
        }
        took = true;
        roll_sound(world, player, 0x3B003); // each banana's, and once more after them all
        roll.banana_fade[i] = 255;
        if (roll.score % 10 == 0) {
            roll_sound(world, player, 0x501F);
        }
        roll.score += 1;
    }
    if (took) {
        roll_sound(world, player, 0x3B003);
    }

    // the sides
    if (roll.at.x < -edge) {
        roll.vel_x *= -1.0f;
        roll.at.x = -edge;
    }
    if (edge < roll.at.x) {
        roll.vel_x *= -1.0f;
        roll.at.x = edge;
    }

    // the letters
    Bounce bounce = {roll.at, roll.roll, roll.speed, roll.vel_x};
    hit_letters(world, player, roll, bounce);
    roll.roll = bounce.roll;
    roll.vel_x = bounce.vel_x;
    roll.speed = bounce.speed;

    // the sounds along the way
    if (-30.0 <= roll.roll && roll.roll < -29.8) {
        roll_sound(world, player, 4); // SoundReq(0x8C): row 140, the announcer's READY
    }
    if (-0.4 <= roll.roll && roll.roll < -0.2) {
        roll_sound(world, player, 5); // SoundReq(0x8D): row 141, GO
    }
    if (roll.roll >= 2900.0 && roll.roll < 2900.2) {
        roll_sound(world, player, 8);
    }
    if (roll.roll >= -5.0 && roll.roll < -3.0) {
        roll_sound(world, player, 0x1E);
    }
    if (roll.goal) {
        const int level = roll_level(roll.score);
        // 20 <= globalAnimTimer - goalTime < 22: asked on two steps running
        if (roll.goal_steps == 20 || roll.goal_steps == 21) {
            roll_sound(world, player, level <= 11 ? 0x59 : level <= 22 ? 0x58 : 0x1B);
        }
        if (!roll.skipped && roll.goal_steps == 55) {
            roll_sound(world, player, 0x1E9);
        }
        if (roll.goal_steps == 300) {
            roll_sound(world, player, 0x126);
        }
    }

    // decomp: credits_draw: the goal, the rise, the fading
    if (roll.speed == 0.0f && !roll.goal && roll.roll >= 2900.0) {
        roll.goal = 1;
        roll.goal_steps = 0;
    }
    if (roll.goal && roll.control == 0) {
        roll.score -= 200;
    }
    if (roll.goal && roll.goal_steps >= 300 && roll.goal_steps <= 540) {
        const float n = static_cast<float>(roll.goal_steps - 300);
        roll.at.y = static_cast<float>(roll.at.y + 0.00136111 * n * n);
    }
    for (std::int16_t& fade : roll.banana_fade) {
        if (fade != 256) {
            fade = static_cast<std::int16_t>(fade <= 0 ? 0 : fade - 10);
        }
    }
    for (RollLetter& letter : roll.letters) {
        if (letter.state == roll_letter_down && letter.fade != 256) {
            letter.fade = static_cast<std::int16_t>(letter.fade <= 0 ? 0 : letter.fade - 10);
        }
    }
    if (roll.goal && roll.goal_steps >= roll_end_steps) {
        roll.done = 1;
    }
}

void start_staff_roll(World& world) {
    std::uint8_t seen[max_players];
    for (int i = 0; i < max_players; ++i) {
        seen[i] = world.roll.players[i].seen;
    }
    std::memset(&world.roll, 0, sizeof world.roll);
    for (int i = 0; i < max_players; ++i) {
        world.roll.players[i].seen = seen[i];
    }
    world.game = Game::one;
    world.stage = roll_stage;
    world.started_stage = 0;
    world.end = StageEnd::staff_roll;
    world.end_steps = 0;
}

// decomp: credits_init
static void load(World& world, const Stage& stage) {
    start_stage(world, stage);
    world.end = StageEnd::staff_roll;
    world.phase = StagePhase::play;
    StaffRoll& roll = world.roll;
    roll.state = RollState::roll;
    roll.steps = 0;
    for (Ball& ball : world.balls) {
        if (!ball.used) {
            continue;
        }
        if (ball.player >= max_players || !plays(world.players[ball.player])) {
            ball.used = 0;
            continue;
        }
        RollPlayer& mine = roll.players[ball.player];
        const std::uint8_t seen = mine.seen;
        std::memset(&mine, 0, sizeof mine);
        mine.used = 1;
        mine.seen = seen;
        mine.at = {0, 0.5f, 0};
        mine.last = mine.at;
        mine.speed = 0.08f;
        mine.roll = roll_start;
        mine.page = 1;
        for (std::int16_t& fade : mine.banana_fade) {
            fade = 256;
        }
        reset_letters(world, mine);
        place_bananas(world, mine);
        ball.state = BallState::play;
        ball.transform = translation(mine.at);
        ball.prev_transform = ball.transform;
        ball.pos = ball.prev_pos = mine.at;
        ball.vel = {0, 0, 0};
        world.players[ball.player].phase = PlayerPhase::waiting;
    }
}

void step_staff_roll(World& world, const Stage& stage) {
    StaffRoll& roll = world.roll;
    roll.steps = static_cast<std::uint16_t>(roll.steps + 1);
    if (roll.state == RollState::load) {
        load(world, stage);
        return;
    }
    bool all_done = true;
    for (Ball& ball : world.balls) {
        if (!ball.used || ball.player >= max_players) {
            continue;
        }
        RollPlayer& mine = roll.players[ball.player];
        if (!mine.used || mine.done) {
            continue;
        }
        step_roll(world, ball.player, mine);
        roll_ball(mine, ball);
        all_done = all_done && mine.done;
    }
    if (all_done && !leave_theatre(world)) {
        start_name_entry(world); // decomp: submode_game_roll_main_func, to SMD_GAME_NAMEENTRY_READY_INIT
    }
}

bool staff_roll_is_sound(const StaffRoll& roll) {
    bool sound = roll.state <= RollState::roll;
    for (const RollPlayer& mine : roll.players) {
        sound = sound && mine.page <= roll_last_page;
        for (const std::int8_t x : mine.banana_x) {
            sound = sound && x >= -9 && x <= 9;
        }
    }
    return sound;
}
