// Monkey Baseball's computer players and the sides' pads. The computer plays as a person would: it
// writes a stick and buttons into its side's pad, mostly by running short scripts of inputs. A side's
// pad is its person's controller, or the computer's when the computer plays that part (or a person is away).
// decomp2: bb_cpu.c, bb_info.c (bb_batter_pad_read, bb_fielder_pad_read)
#include "world/baseball.hpp"

#include "math/trig.hpp"
#include "world/step.hpp"
#include "world/target.hpp"

#include <algorithm>
#include <cstdlib>

namespace {

// decomp2: BbCpuPad.flags
constexpr std::uint8_t pad_next = 1, pad_running = 2, pad_last = 4, pad_now = 8;

// one input of a script: the stick for some steps, a button for some, or the end
struct ScriptInput {
    std::uint8_t kind; // 0 the end, 1 the stick, 3 a button
    std::int8_t x, y;
    std::uint8_t pad;
    std::uint16_t button;
    std::uint16_t frames;
};

constexpr ScriptInput stick(int x, int y, int frames) {
    return {1, static_cast<std::int8_t>(x), static_cast<std::int8_t>(y), 0, 0, static_cast<std::uint16_t>(frames)};
}
constexpr ScriptInput press(std::uint16_t button, int frames) {
    return {3, 0, 0, 0, button, static_cast<std::uint16_t>(frames)};
}
constexpr ScriptInput end = {0, 0, 0, 0, 0, 0};

// decomp2: bbCpuScript1 to 55
constexpr ScriptInput s1[] = {stick(-40, 0, 30), end}, s2[] = {stick(-40, 0, 25), end},
                      s3[] = {stick(-40, 0, 20), end}, s4[] = {stick(-40, 0, 15), end},
                      s5[] = {stick(-40, 0, 10), end}, s6[] = {stick(40, 0, 30), end},
                      s7[] = {stick(40, 0, 25), end}, s8[] = {stick(40, 0, 20), end},
                      s9[] = {stick(40, 0, 15), end}, s10[] = {stick(40, 0, 10), end},
                      s11[] = {stick(0, -60, 60), end}, s12[] = {stick(60, -60, 60), end},
                      s13[] = {stick(-60, -60, 60), end}, s14[] = {stick(0, 60, 60), end},
                      s15[] = {stick(60, 60, 60), end}, s16[] = {stick(-60, 60, 60), end},
                      s17[] = {stick(0, 0, 60), end}, s18[] = {stick(60, 0, 60), end},
                      s19[] = {stick(-60, 0, 60), end}, s20[] = {press(button_a, 1), end},
                      s21[] = {stick(0, -60, 30), end}, s22[] = {stick(0, 60, 300), end},
                      s23[] = {stick(60, -60, 30), end}, s24[] = {stick(-60, -60, 30), end},
                      s25[] = {stick(0, -60, 8), stick(0, 60, 60), stick(0, -60, 10), end},
                      s26[] = {stick(0, -60, 15), stick(0, 60, 20), stick(0, -60, 10), end},
                      s27[] = {stick(0, 60, 50), stick(0, -60, 20), end},
                      s28[] = {stick(0, -60, 5), stick(0, 60, 5), stick(0, -60, 5), stick(0, 60, 5),
                               stick(0, -60, 20), end},
                      s29[] = {stick(0, -60, 15), stick(0, 60, 60), end},
                      s30[] = {stick(0, -60, 21), stick(0, 60, 30), end},
                      s31[] = {stick(0, 60, 40), stick(0, -60, 8), stick(0, 60, 60), end},
                      s32[] = {stick(0, 60, 100), stick(0, -60, 60), stick(0, -60, 20), end},
                      s33[] = {stick(0, -60, 15), stick(0, 60, 40), stick(0, -60, 30), end},
                      s34[] = {stick(60, 60, 40), stick(-60, -60, 9), stick(-60, 60, 60), end},
                      s35[] = {stick(-60, -60, 14), stick(-60, 60, 40), stick(60, -60, 30), end},
                      s36[] = {stick(0, -70, 40), end}, s37[] = {press(button_a, 1), end},
                      s38[] = {stick(60, 0, 1), end}, s39[] = {stick(-60, 0, 1), end},
                      s40[] = {stick(0, 60, 1), end}, s41[] = {stick(0, -60, 1), end},
                      s42[] = {stick(60, 60, 1), end}, s43[] = {stick(60, -60, 1), end},
                      s44[] = {stick(-60, 60, 1), end}, s45[] = {stick(-60, -60, 1), end},
                      s46[] = {stick(30, 0, 1), end}, s47[] = {stick(60, 0, 4), end},
                      s48[] = {stick(60, 0, 4), end}, s49[] = {stick(-30, 0, 1), end},
                      s50[] = {stick(-60, 0, 4), end}, s51[] = {stick(-60, 0, 4), end},
                      s52[] = {stick(60, 0, 1), end}, s53[] = {stick(-60, 0, 1), end},
                      s54[] = {press(button_r, 1), end}, s55[] = {press(button_l, 1), end};
constexpr int walk_script = 56; // the batter's walk, made as it goes
constexpr int script_count = 57;
constexpr const ScriptInput* scripts[script_count] = {
    nullptr, s1,  s2,  s3,  s4,  s5,  s6,  s7,  s8,  s9,  s10, s11, s12, s13, s14, s15, s16, s17, s18,
    s19,     s20, s21, s22, s23, s24, s25, s26, s27, s28, s29, s30, s31, s32, s33, s34, s35, s36, s37,
    s38,     s39, s40, s41, s42, s43, s44, s45, s46, s47, s48, s49, s50, s51, s52, s53, s54, s55, nullptr};
constexpr std::uint8_t script_lengths[script_count] = {0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                                                       1, 1, 1, 1, 1, 1, 3, 3, 2, 5, 2, 2, 3, 3, 3, 3, 3, 1, 1,
                                                       1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};

constexpr std::uint8_t moves[10] = {1, 6, 2, 7, 3, 8, 4, 9, 5, 10}; // where to stand on the mound
// by level: the formation for the pockets, a safe one, any (the rest)
constexpr float formation_chances[5][2] = {{0.3f, 0.4f}, {0.3f, 0.5f}, {0.4f, 0.5f}, {0.5f, 0.4f}, {0.6f, 0.3f}};
constexpr std::uint8_t draw_formations[8] = {0, 1, 2, 3, 4, 5, 6, 7};
constexpr std::uint8_t safe_formations[3] = {0, 4, 7};
constexpr std::uint8_t throws[9] = {11, 12, 13, 14, 15, 16, 17, 18, 19};
// the pitch: plain, then three kinds that change speed
constexpr std::uint8_t pitches[4][5] = {{21, 22, 23, 24}, {25, 26, 27, 28, 29}, {30, 31, 32, 33}, {34, 35, 36}};
constexpr std::uint8_t pitch_counts[4] = {4, 5, 4, 3};
constexpr float pitch_chances[5][4] = {{0.6f, 0.3f, 0.1f, 0.0f}, {0.5f, 0.4f, 0.1f, 0.0f}, {0.4f, 0.5f, 0.1f, 0.0f},
                                       {0.1f, 0.3f, 0.5f, 0.1f}, {0.1f, 0.2f, 0.5f, 0.2f}};
// what the nine pockets are worth in each draw, right to left
constexpr std::uint8_t pocket_values[8][9] = {{3, 0, 1, 1, 2, 1, 1, 0, 3}, {3, 3, 2, 0, 1, 0, 1, 0, 2},
                                              {2, 0, 1, 0, 1, 0, 2, 3, 3}, {0, 2, 0, 1, 0, 1, 0, 2, 0},
                                              {1, 1, 1, 1, 1, 1, 1, 1, 1}, {2, 0, 1, 3, 2, 3, 1, 0, 2},
                                              {0, 0, 0, 0, 0, 0, 0, 0, 0}, {3, 1, 2, 2, 3, 2, 2, 1, 3}};
// which of them each formation covers
constexpr std::uint8_t covered[8][9] = {{0, 1, 1, 0, 0, 0, 1, 1, 0}, {0, 0, 0, 0, 1, 1, 0, 1, 1},
                                        {0, 1, 0, 0, 1, 0, 1, 0, 1}, {0, 1, 0, 1, 0, 1, 0, 1, 0},
                                        {1, 1, 0, 1, 1, 0, 0, 0, 0}, {1, 0, 1, 0, 0, 1, 0, 1, 0},
                                        {0, 0, 1, 1, 1, 1, 0, 0, 0}, {1, 0, 0, 1, 0, 1, 0, 1, 0}};
constexpr float target_chances[5] = {0.2f, 0.25f, 0.3f, 0.35f, 0.4f};
// the walk while the pitch comes: a long one forward, a long one back, a short one forward. Every level
// picks the first or the last (the decomp's sum starts again each time round)
constexpr std::uint8_t step_frames[3] = {60, 60, 10};
constexpr std::int16_t step_sticks[3] = {40, -40, 40};
constexpr float aim_chance = 0.3333f;
constexpr float aims[3] = {0.2f, -0.2f, 0.0f};
constexpr float aim_errors[5] = {0.15f, 0.1f, 0.05f, 0.03f, 0.0f};
constexpr float tolerances[5] = {0.15f, 0.12f, 0.1f, 0.05f, 0.03f};
// how far in front of the batter to meet the ball, by side of the plate and pocket
constexpr float swing_distances[2][9] = {{0.0f, 0.0f, 0.0f, 0.0f, 0.5f, 2.0f, 1.9f, 1.75f, 1.6f},
                                         {1.7f, 1.8f, 2.0f, 2.05f, 0.5f, 0.0f, 0.0f, 0.0f, -0.05f}};
constexpr float look_distances[5][3] = {{7.0f, 6.0f, 5.0f}, {6.0f, 6.5f, 4.8f}, {5.0f, 4.5f, 4.0f},
                                        {4.5f, 4.0f, 3.8f}, {4.0f, 3.8f, 3.5f}};
constexpr float look_chances[5] = {0.1f, 0.2f, 0.3f, 0.4f, 0.5f};

constexpr int batter_cpu = 0, pitcher_cpu = 1, fielders_cpu = 2;
constexpr int batting_pad = 0, fielding_pad = 1;

int level(const World& world) {
    return (world.baseball_rules.level + 2) % 5;
}

int rand15(World& world) {
    return to_int(random_part(world) * 32767.0f);
}

ScriptInput script_input(const BaseballCpuPad& pad) {
    if (pad.script == walk_script) {
        return pad.pos == 0 ? stick(pad.walk_x, pad.walk_y, 1) : end;
    }
    const ScriptInput* script = pad.script < script_count ? scripts[pad.script] : nullptr;
    if (script == nullptr || pad.pos >= script_lengths[pad.script]) {
        return end;
    }
    return script[pad.pos];
}

// decomp2: bb_cpu_play: after the one that is running
void play(BaseballCpuPad& pad, int script) {
    if (!(pad.flags & pad_now)) {
        pad.flags |= pad_next;
        pad.next = static_cast<std::uint8_t>(script);
    }
}

// decomp2: bb_cpu_play_now: at once (and over again every step, as the original never clears it)
void play_now(BaseballCpuPad& pad, int script) {
    pad.flags = static_cast<std::uint8_t>((pad.flags | pad_now) & ~pad_running);
    pad.timer = 0;
    pad.next = static_cast<std::uint8_t>(script);
}

// decomp2: bb_cpu_pad_next, bb_cpu_pad_run, bb_cpu_pad_get
BaseballPad run_pad(BaseballCpuPad& pad) {
    if (pad.flags & pad_now) {
        pad.flags = static_cast<std::uint8_t>(pad.flags & ~(pad_last | pad_running));
        pad.script = pad.next;
        pad.pos = 0;
        pad.timer = 0;
        pad.x = pad.y = 0;
        pad.buttons = 0;
    } else if (pad.timer == 0 && !(pad.flags & pad_running) && (pad.flags & pad_next)) {
        pad.flags = static_cast<std::uint8_t>(pad.flags & ~pad_next);
        pad.script = pad.next;
        pad.pos = 0;
    }
    if (pad.script != 0 && pad.timer == 0) {
        pad.flags |= pad_running;
        const ScriptInput input = script_input(pad);
        switch (input.kind) {
        case 1:
            pad.x = input.x;
            pad.y = input.y;
            pad.timer = input.frames;
            pad.pos += 1;
            break;
        case 3:
            pad.buttons = static_cast<std::uint16_t>(pad.buttons | input.button);
            pad.timer = input.frames;
            pad.pos += 1;
            break;
        default:
            pad.script = 0;
            pad.pos = 0;
            break;
        }
        if (pad.script == 0 || script_input(pad).kind == 0) {
            pad.flags |= pad_last;
        }
    }
    BaseballPad out = {};
    if (pad.script == 0 || pad.timer == 0) {
        return out;
    }
    out = {pad.x, pad.y, pad.buttons};
    pad.timer -= 1;
    if (pad.timer == 0) {
        pad.x = pad.y = 0;
        pad.buttons = 0;
        if (pad.flags & pad_last) {
            pad.flags = static_cast<std::uint8_t>(pad.flags & ~(pad_last | pad_running));
            pad.script = 0;
        }
    }
    return out;
}

// decomp2: bb_cpu_set_step: a new step starts the pad over
void set_step(BaseballCpu& cpu, BaseballCpuPad& pad, int step) {
    if (cpu.step == step) {
        return;
    }
    pad = {};
    cpu.step = static_cast<std::uint8_t>(step);
    cpu.timer = cpu.swing_timer = 0;
    cpu.will_swing = cpu.looks = cpu.state = 0;
}

// decomp2: bb_cpu_choose_formation: a new one the first time, after a run, and one time in ten
void choose_formation(World& world, BaseballCpu& cpu) {
    Baseball& baseball = world.baseball;
    bool choose = false;
    if (!baseball.cpu_chosen) {
        baseball.cpu_chosen = 1;
        choose = true;
    }
    if (baseball.cpu_runs != baseball.cpu_last_runs) {
        choose = true;
    }
    if (random_part(world) < 0.1f) {
        choose = true;
    }
    if (!choose) {
        return;
    }
    const float r = random_part(world);
    float sum = 0;
    int kind = 0;
    for (; kind < 2; ++kind) {
        sum += formation_chances[level(world)][kind];
        if (r < sum) {
            break;
        }
    }
    if (kind == 0) {
        cpu.formation = draw_formations[baseball.draw % baseball_draws];
    } else if (kind == 1) {
        cpu.formation = safe_formations[rand15(world) % 3];
    } else {
        cpu.formation = static_cast<std::uint8_t>(rand15(world) % baseball_formations);
    }
}

// decomp2: bb_cpu_change_formation: R or L, the short way round
void change_formation(const World& world, const BaseballCpu& cpu, BaseballCpuPad& pad) {
    const int diff = cpu.formation - world.baseball.formation;
    if (diff == 0) {
        return;
    }
    const bool up = std::abs(diff) > 4 ? diff < 0 : diff > 0;
    play(pad, up ? 54 : 55);
}

// decomp2: bb_cpu_mound: the formation from step 20, a walk at 25, the throw at 100
void step_mound(World& world, BaseballCpu& cpu, BaseballCpuPad& pad) {
    if (cpu.timer < 20) {
        return;
    }
    if (cpu.state == 0) {
        choose_formation(world, cpu);
        cpu.state = 1;
    } else {
        change_formation(world, cpu, pad);
    }
    if (cpu.timer == 25) {
        play(pad, moves[rand15(world) % 10]);
    }
    if (cpu.timer == 100) {
        play(pad, 20);
    }
}

// decomp2: bb_cpu_choose_pitch
int choose_pitch(World& world) {
    const float r = random_part(world);
    float sum = 0;
    int kind = 0;
    for (int i = 0; i < 4; ++i) {
        sum += pitch_chances[level(world)][i];
        if (r <= sum) {
            kind = i;
            break;
        }
    }
    return pitches[kind][rand15(world) % pitch_counts[kind]];
}

// decomp2: bb_cpu_guard: the fielder nearest the ball, of those it hasn't passed, steps into its way
void step_guard(World& world, BaseballCpuPad& pad) {
    const Vec3 ball = world.balls[baseball_ball].pos;
    const auto fielder = [&](int i) { return world.balls[static_cast<std::size_t>(baseball_first_fielder + i)].pos; };
    int ahead[baseball_fielders] = {};
    int n = 0;
    for (int i = 0; i < baseball_fielders; ++i) {
        if (ball.z > fielder(i).z - 0.2f) {
            ahead[n++] = i;
        }
    }
    if (n == 0) {
        for (int i = 0; i < baseball_fielders; ++i) {
            ahead[n++] = i;
        }
    }
    int nearest = 0;
    float best = 0;
    for (int i = 0; i < n; ++i) {
        const Vec3 at = fielder(ahead[i]);
        const float dist = square_root(sum_of_squares(ball.x - at.x, ball.z - at.z));
        if (i == 0 || dist < best) {
            best = dist;
            nearest = ahead[i];
        }
    }
    const float dx = ball.x - fielder(nearest).x;
    if (std::abs(dx) > 0.4f) {
        play(pad, dx > 0 ? 52 : 53);
    }
}

// decomp2: bb_cpu_field_main: the pitcher and the fielders share one pad
BaseballPad field_main(World& world) {
    Baseball& baseball = world.baseball;
    BaseballCpu& pitcher = baseball.cpus[pitcher_cpu];
    BaseballCpu& fielders = baseball.cpus[fielders_cpu];
    BaseballCpuPad& pad = baseball.cpu_pads[fielding_pad];
    int ball_step = 3, fielder_step = 0;
    switch (baseball.phase) {
    case BaseballPhase::ready:
        ball_step = 0;
        break;
    case BaseballPhase::wind_up:
        ball_step = 1;
        break;
    case BaseballPhase::pitch:
        ball_step = 2;
        break;
    case BaseballPhase::hit:
        fielder_step = 1;
        break;
    default:
        fielder_step = 3;
        break;
    }
    set_step(pitcher, pad, ball_step);
    if (ball_step == 0) {
        step_mound(world, pitcher, pad);
    } else if (ball_step == 1 && pitcher.timer == 0) {
        play(pad, throws[rand15(world) % 9]); // decomp2: bb_cpu_throw
    } else if (ball_step == 2 && pitcher.timer == 5) {
        pitcher.pitch = static_cast<std::uint8_t>(choose_pitch(world)); // decomp2: bb_cpu_pitch
        play(pad, pitcher.pitch);
    }
    set_step(fielders, pad, fielder_step);
    if (fielder_step == 1) {
        step_guard(world, pad);
    }
    const BaseballPad out = run_pad(pad);
    pitcher.timer += 1;
    fielders.timer += 1;
    return out;
}

// decomp2: bb_cpu_choose_step, bb_cpu_choose_aim
void choose_walk_and_aim(World& world, BaseballCpu& cpu) {
    cpu.step_kind = random_part(world) <= aim_chance ? 0 : 2;
    cpu.step_timer = static_cast<std::uint8_t>(static_cast<float>(step_frames[cpu.step_kind]) * random_part(world));
    cpu.step_y = static_cast<std::int16_t>(random_part(world) * step_sticks[cpu.step_kind]);
    const float r = random_part(world);
    const int kind = r <= aim_chance ? 0 : r <= 2 * aim_chance ? 1 : 2;
    float error = random_part(world) * aim_errors[level(world)];
    if (random_part(world) < 0.5f) {
        error = -error;
    }
    cpu.aim = error + aims[kind];
    cpu.tolerance = tolerances[level(world)];
}

// decomp2: bb_cpu_bat_ready: a pocket to bat at, the best no fielder covers
void bat_ready(World& world, BaseballCpu& cpu) {
    const Baseball& baseball = world.baseball;
    const int draw = baseball.draw % baseball_draws, formation = baseball.formation % baseball_formations;
    std::uint8_t pockets[5] = {}, values[5] = {};
    int n = 0;
    for (int i = 0; i < baseball_pockets && n < 5; ++i) {
        if (pocket_values[draw][i] != 0 && covered[formation][i] == 0) {
            pockets[n] = static_cast<std::uint8_t>(8 - i);
            values[n] = pocket_values[draw][i];
            n += 1;
        }
    }
    for (int j = 0; j < n - 1; ++j) {
        for (int i = j; i < n - 1; ++i) {
            if (values[i] < values[i + 1]) {
                std::swap(values[i], values[i + 1]);
                std::swap(pockets[i], pockets[i + 1]);
            }
        }
    }
    // the first is taken at the level's chance, else any pocket
    if (n != 0 && random_part(world) < target_chances[level(world)]) {
        cpu.target = pockets[0];
    } else {
        cpu.target = static_cast<std::uint8_t>(rand15(world) % baseball_pockets);
    }
    choose_walk_and_aim(world, cpu);
    cpu.following = 1;
}

// the decomp's side: 0 stands at x -1.2
int plate_side(const Baseball& baseball) {
    return baseball.batter_home.x < 0 ? 0 : 1;
}

// decomp2: bb_cpu_judge_pitch: three looks as the pitch comes nearer: swing, and when?
void judge_pitch(World& world, BaseballCpu& cpu) {
    const Baseball& baseball = world.baseball;
    const Vec3 ball = world.balls[baseball_ball].pos;
    const Vec3 batter = world.balls[baseball_batter].pos;
    const float speed = baseball.phase == BaseballPhase::pitch ? baseball.ball_vel.z : 0.0f;
    if (speed == 0) {
        return;
    }
    if (std::abs(batter.z - ball.z) < 2.3f && std::abs(ball.x) > 0.85f) {
        cpu.will_swing = 0;
        return;
    }
    if (cpu.looks >= 3 || batter.z - ball.z >= look_distances[level(world)][cpu.looks]) {
        return;
    }
    if (cpu.looks != 0 && look_chances[level(world)] < random_part(world)) {
        cpu.looks += 1;
        return;
    }
    cpu.looks += 1;
    const float meet = swing_distances[plate_side(baseball)][cpu.target % baseball_pockets];
    int frames = 0;
    float z = ball.z;
    while (frames < 600) {
        z += speed;
        frames += 1;
        if (batter.z - z < meet) {
            break;
        }
    }
    cpu.will_swing = 1;
    cpu.swing_timer = static_cast<std::uint32_t>(std::max(frames - 7, 1));
}

// decomp2: bb_cpu_bat_wait: walk to where the ball comes, and swing
void bat_wait(World& world, BaseballCpu& cpu, BaseballCpuPad& pad) {
    const Vec3 ball = world.balls[baseball_ball].pos;
    const Vec3 batter = world.balls[baseball_batter].pos;
    bool moves = false;
    int y = 0;
    if (cpu.step_timer != 0) {
        cpu.step_timer -= 1;
        y = cpu.step_y;
        moves = true;
    }
    const float reach = plate_side(world.baseball) == 0 ? 1.2f : -1.2f;
    const float dx = batter.x + reach + cpu.aim - ball.x;
    if (std::abs(dx) > cpu.tolerance) {
        cpu.following = 1;
    }
    int x = 0;
    if (cpu.following == 1) {
        if (std::abs(dx) >= 0.01f) {
            x = dx > 0 ? -40 : 40;
            moves = true;
        } else {
            cpu.following = 0;
        }
    }
    if (moves) {
        pad.walk_x = static_cast<std::int8_t>(x);
        pad.walk_y = static_cast<std::int8_t>(y);
        play(pad, walk_script);
    }
    judge_pitch(world, cpu);
    if (cpu.will_swing && cpu.swing_timer != 0) {
        cpu.swing_timer -= 1;
        if (cpu.swing_timer == 0) {
            cpu.will_swing = 0;
            play_now(pad, 37);
        }
    }
}

// decomp2: bb_cpu_bat_main. The batter's steps: 1 ready, 2 the stance, 3 waiting, 4 on
BaseballPad bat_main(World& world) {
    Baseball& baseball = world.baseball;
    BaseballCpu& cpu = baseball.cpus[batter_cpu];
    BaseballCpuPad& pad = baseball.cpu_pads[batting_pad];
    int step = 4;
    if (baseball.phase == BaseballPhase::ready) {
        step = 1;
    } else if (baseball.phase == BaseballPhase::wind_up && baseball.steps <= 1) {
        step = 2;
    } else if ((baseball.phase == BaseballPhase::wind_up || baseball.phase == BaseballPhase::pitch) &&
               !baseball.swung) {
        step = 3;
    }
    set_step(cpu, pad, step);
    if (step == 2) {
        bat_ready(world, cpu);
    } else if (step == 3) {
        bat_wait(world, cpu, pad);
    }
    const BaseballPad out = run_pad(pad);
    cpu.timer += 1;
    return out;
}

// a person's pad: the stick, buttons newly pressed and L and R held. decomp2: bb_pad_read_stick, bb_pad_read_buttons
BaseballPad person_pad(const World& world, int player) {
    const Player& who = world.players[player];
    const std::uint16_t pressed = static_cast<std::uint16_t>(who.input.held & ~who.last_input.held);
    const std::uint16_t held = static_cast<std::uint16_t>(who.input.held & (button_l | button_r));
    return {who.input.stick_x, who.input.stick_y, static_cast<std::uint16_t>(pressed | held)};
}

} // namespace

bool baseball_human(int player) {
    return player < max_players;
}

void read_baseball_pads(World& world) {
    Baseball& baseball = world.baseball;
    // a person who is away is played by the computer, which starts its steps afresh when it takes over
    constexpr std::uint8_t not_playing = 0xFF;
    const bool batter = baseball_human(baseball.batter) && !count_idle_turn(world, baseball.batter, true);
    if (batter) {
        baseball.cpus[batter_cpu].step = not_playing;
    }
    baseball.pads[batting_pad] = batter ? person_pad(world, baseball.batter) : bat_main(world);
    const bool pitcher = baseball_human(baseball.pitcher) && !count_idle_turn(world, baseball.pitcher, true);
    if (pitcher) {
        baseball.cpus[pitcher_cpu].step = baseball.cpus[fielders_cpu].step = not_playing;
    }
    baseball.pads[fielding_pad] = pitcher ? person_pad(world, baseball.pitcher) : field_main(world);
}

void note_baseball_runs(World& world) {
    Baseball& baseball = world.baseball;
    baseball.cpu_last_runs = baseball.cpu_runs;
    baseball.cpu_runs = baseball.sides[static_cast<std::size_t>(baseball_batting(baseball))].runs;
}

bool baseball_cpu_is_sound(const Baseball& baseball) {
    bool sound = baseball.cpu_chosen <= 1;
    for (const BaseballCpuPad& pad : baseball.cpu_pads) {
        sound = sound && pad.script < script_count && pad.next < script_count && pad.pos <= 8;
    }
    for (const BaseballCpu& cpu : baseball.cpus) {
        sound = sound && cpu.step_kind < 3 && cpu.looks <= 3 && cpu.target < baseball_pockets &&
                cpu.formation < baseball_formations;
    }
    return sound;
}
