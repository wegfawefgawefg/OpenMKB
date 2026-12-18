// Game 2's staff roll's floor: the credit lines' letters, the rows of bananas, the drop, the stars
// and bunches. decomp2: staff_roll.c g_staff_roll_name_align, fn_2_186F4 .. fn_2_1ABD8
#include "world/staff_roll2.hpp"

#include "math/trig.hpp"
#include "world/collide.hpp"
#include "world/ending_steps.hpp"
#include "world/staff_roll2_steps.hpp"

static constexpr char roll2_chars[34] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ+&,./2-";
static constexpr float roll2_char_widths[33] = {
    1.0f, 1.0f, 1.0f, 1.1f, 1.15f, 1.0f, 1.0f, 1.1f, 0.85f, 0.9f, 1.15f, 1.1f, 1.3f, 1.25f, 1.2f, 1.0f, 1.0f,
    1.0f, 1.0f, 1.0f, 1.3f, 1.0f, 1.2f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.9f, 0.9f, 0.9f, 1.0f, 0.9f,
};
static constexpr float letter_radius = 0.4f;
static constexpr float big_scale = 0.75f; // a word's first letter
static constexpr float small_scale = 0.55f;

static const Roll2Line& line_of(int line) {
    return line < roll2_first_b ? roll2_lines_a[line] : roll2_lines_b[line - roll2_first_b];
}

static float letter_scale(const char* text, int j) {
    return j == 0 || text[j - 1] == '+' ? big_scale : small_scale;
}

static int text_length(const char* text) {
    int n = 0;
    while (text[n] != '\0' && n < roll2_line_letters) {
        ++n;
    }
    return n;
}

// decomp2: g_staff_roll_name_align, one line
static int lay_line(int line, int align, float x[roll2_line_letters + 1]) {
    const Roll2Line& at = line_of(line);
    const char* text = at.text;
    const int len = text_length(text);
    float w1 = 0, w2 = 0;
    x[0] = 0;
    for (int j = 1; j <= len; ++j) {
        x[j] = 0;
        if (text[j] == '+') {
            x[j] = small_scale + x[j - 1];
            continue;
        }
        for (int k = 0; k < 33; ++k) {
            if (roll2_chars[k] == text[j]) {
                w1 = static_cast<float>(roll2_char_widths[k] * letter_scale(text, j) / 2.0);
            }
            if (roll2_chars[k] == text[j - 1]) {
                w2 = static_cast<float>(roll2_char_widths[k] * letter_scale(text, j - 1) / 2.0);
            }
            if (w1 != 0 && w2 != 0) {
                x[j] = w2 + (w1 + x[j - 1]);
            }
        }
    }
    const float width = x[len];
    const int pattern = line < roll2_first_b ? roll2_align_patterns[align % 5][line] : at.pattern;
    float off = 0;
    switch (at.align) {
    case 4:
        // the original keeps it in an int
        off = pattern == 1 ? -7.0f
              : pattern == 2 ? static_cast<float>(static_cast<int>(7.2f - width))
                             : static_cast<float>(static_cast<int>(-width / 2.0));
        break;
    case 5:
        if (line > 0) {
            float above[roll2_line_letters + 1];
            lay_line(line - 1, align, above);
            off = static_cast<float>(static_cast<int>(above[0]));
        }
        break;
    default:
        for (int j = 0; j <= len; ++j) {
            x[j] = static_cast<float>(x[j] - (width / 2.0 - 0.5));
        }
        return len;
    }
    for (int j = 0; j <= len; ++j) {
        x[j] += off;
    }
    return len;
}

int roll2_line(int line, int align, const char*& text, float& y, float x[roll2_line_letters + 1]) {
    if (line < 0 || line >= roll2_lines) {
        text = "";
        y = 0;
        return 0;
    }
    text = line_of(line).text;
    y = line_of(line).y;
    return lay_line(line, align, x);
}

void roll2_swell(float& scale, int t) {
    if (t < 10) {
        scale += sine(static_cast<std::int16_t>(t * 0x62));
    } else if (scale > 0.0) {
        scale -= sine(static_cast<std::int16_t>(t * 8));
    }
}

static void place_drop(Roll2Player& roll) {
    static constexpr float across[13] = {-6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6};
    // decomp2: g_smth_with_staff_roll_init_4: 13 columns, rows 2 apart, every other one raised
    float y = 0.1f;
    int row = 0;
    for (int i = 0; i < roll2_drop_bananas; ++i) {
        if (i > 0 && i % 10 == 0) {
            row++;
            y = row % 2 != 0 ? 1.1f : 0.1f;
        } else if (i > 0) {
            y = static_cast<float>(2.0 + y);
        }
        Roll2Item& item = roll.drop[i];
        item = {};
        item.type = 2;
        item.scale = 0.8f;
        item.pos = {i == 0 ? -6.0f : across[i / 10], static_cast<float>(y + 320.0), 0};
    }
}

void lay_floor2(World& world, Roll2Player& roll) {
    roll.align = static_cast<std::uint8_t>(ending_rand(world) % 5);
    roll.letter_count = 0;
    for (int line = 0; line < roll2_lines; ++line) {
        roll.knocked[line] = 0;
        for (const char* c = line_of(line).text; *c != '\0'; ++c) {
            roll.letter_count += *c != '+' ? 1 : 0;
        }
    }
    for (Roll2Letter& letter : roll.flying) {
        letter = {};
    }
    // decomp2: g_staff_roll_banana_set
    for (int i = 0; i < roll2_row_bananas; ++i) {
        Roll2Item& item = roll.rows[i];
        item = {};
        item.type = 2;
        item.scale = 0.8f;
        item.pos = i < 30 ? roll2_banana_sets[31][i] : i < 60 ? roll2_banana_sets[33][i - 30] : roll2_banana_sets[0][i - 60];
        item.pos.y = static_cast<float>(item.pos.y + (i < 30 ? 20.0 : i < 60 ? 40.0 : 0.0));
    }
    place_drop(roll);
    // decomp2: g_smth_with_staff_roll_init_3
    for (int i = 0; i < roll2_pickups; ++i) {
        Roll2Item& item = roll.pickups[i];
        item = {};
        item.type = i < roll2_stars ? 0 : 1;
        if (i < roll2_stars) {
            item.pos = {static_cast<float>(ending_rand(world) % 4 - 2), static_cast<float>(static_cast<int>(roll2_item_row_y[i])), 0};
            item.scale = 0.05f;
        } else {
            item.pos = roll2_item_line[i - roll2_stars];
            item.pos.x = static_cast<float>(ending_rand(world) % 14 - 6.5);
            item.scale = 1.5f;
        }
    }
    roll.confetti_seed = static_cast<std::uint32_t>(ending_rand(world)) << 15 | static_cast<std::uint32_t>(ending_rand(world));
    roll.confetti_rise = 0;
}

Vec3 roll2_confetti(const Roll2Player& roll, int i) {
    // decomp2: g_smth_with_staff_roll_init_5's rand()s, from the roll's seed
    std::uint32_t h = roll.confetti_seed ^ static_cast<std::uint32_t>(i) * 0x9E3779B9u;
    const auto next = [&h]() {
        h ^= h << 13;
        h ^= h >> 17;
        h ^= h << 5;
        return static_cast<int>(h & 0x7FFF);
    };
    const float x = static_cast<float>((next() % 20 - 10.0) / 2.0);
    const float z = static_cast<float>((next() % 20 - 10.0) / 2.0);
    const float y = static_cast<float>(next() % 40) - 60.0f;
    return {x, y + roll.confetti_rise, z};
}

Vec3 roll2_tilted(Vec3 v) {
    const float c = cosine(roll2_tilt), s = sine(roll2_tilt);
    return {v.x, v.y * c - v.z * s, v.y * s + v.z * c};
}

static Roll2Letter* free_letter(Roll2Player& roll) {
    Roll2Letter* oldest = &roll.flying[0];
    for (Roll2Letter& letter : roll.flying) {
        if (!letter.used) {
            return &letter;
        }
        oldest = letter.timer > oldest->timer ? &letter : oldest;
    }
    return oldest;
}

// decomp2: fn_2_189B0
static void hit_letter(World& world, int player, Roll2Player& roll) {
    if (roll.power == 0 && roll.hit_sound == 0) {
        roll2_row(world, player, 8); // SoundReq: row 8, the ball's bump (id 105)
        roll.hit_sound = 5;
    }
    if (roll.power == 0 && roll.voice == 0) {
        roll2_sound(world, player, 0x17); // the character's
        roll.voice = 30;
    }
    if (roll.power == 0) {
        roll.score--;
    }
    if (roll.power != 0 && roll.hit_sound == 0) {
        roll2_row(world, player, 8); // SoundReq: row 8, the ball's bump (id 105)
        roll.hit_sound = 5;
    }
    roll.letter_hits++;
}

// decomp2: fn_2_186F4, fn_2_18C48
void hit_letters2(World& world, int player, Roll2Player& roll) {
    const float ball_radius = static_cast<float>(roll.scale / 2.0);
    roll.hit_sound = static_cast<std::uint8_t>(roll.hit_sound > 0 ? roll.hit_sound - 1 : 0);
    roll.voice = static_cast<std::uint8_t>(roll.voice > 0 ? roll.voice - 1 : 0);
    for (int line = 0; line < roll2_lines && roll.scroll > -19.0; ++line) {
        const Roll2Line& at = line_of(line);
        if (at.y > 3.0 + roll2_floor_edge + roll.scroll || at.y + 0.4 < roll.scroll - (3.0 + roll2_floor_edge)) {
            continue;
        }
        float x[roll2_line_letters + 1];
        const int len = lay_line(line, roll.align, x);
        for (int j = 0; j < len; ++j) {
            if (at.text[j] == '+' || (roll.knocked[line] >> j & 1) != 0) {
                continue;
            }
            const float y = at.text[j] == '-' ? static_cast<float>(0.4 + at.y) : at.y;
            const float scale = letter_scale(at.text, j);
            const Vec3 was = {x[j], static_cast<float>(y - roll.last_scroll + scale / 2.0), 0};
            const Vec3 now = {x[j], static_cast<float>(y - roll.scroll + scale / 2.0), 0};
            if (!moving_spheres_touch(was, now, roll.last_ball, roll.ball, letter_radius, ball_radius)) {
                continue;
            }
            roll.knocked[line] |= 1u << j;
            Roll2Letter& flying = *free_letter(roll);
            flying = {y, 0.15f, scale, static_cast<std::uint8_t>(line), static_cast<std::uint8_t>(j), 0, 1};
            hit_letter(world, player, roll);
        }
    }
    for (Roll2Letter& letter : roll.flying) {
        if (!letter.used) {
            continue;
        }
        letter.timer = static_cast<std::uint8_t>(letter.timer < 255 ? letter.timer + 1 : 255);
        letter.y += letter.vel_y;
        letter.vel_y = static_cast<float>(letter.vel_y - 0.0098);
        if (letter.timer < 10) {
            letter.scale += sine(static_cast<std::int16_t>(letter.timer * 0x62));
        } else if (letter.scale > small_scale) {
            letter.scale -= sine(static_cast<std::int16_t>(letter.timer * 0x18));
        }
        if (letter.y - roll.scroll < -1.0 - roll2_floor_edge) {
            letter.used = 0;
        }
    }
}

// decomp2: fn_2_192FC: by the section's kind and the bananas taken in the last; never the same twice
static int choose_pattern(Roll2Player& roll, int section) {
    static constexpr std::int8_t kinds[25] = {0, 2, 4, 1, 4, 5, 3, 1, 3, 4, 1, 2, 3, 4, 1, 0, 3, 1, 3, 1, 5, 5, 1, 3, 6};
    if (section < 0 || section >= 25 || section == 15) {
        return section == 15 ? -1 : 0;
    }
    const int kind = kinds[section];
    if (section == 16) {
        roll.section_hits[16] /= 4;
    }
    int pattern = 0;
    const int last = roll.curr_section - 1;
    if (kind != 0) {
        const int taken = last >= 0 && last < 25 ? roll.section_hits[last] : 0;
        const int base = (kind - 1) * 5;
        pattern = base + (taken <= 15 ? 1 : taken <= 20 ? 2 : taken <= 23 ? 3 : taken <= 25 ? 4 : 5);
    }
    if (section > 0 && pattern == roll.section_pattern[section - 1]) {
        pattern += pattern % 5 != 0 ? 1 : -1;
    }
    roll.section_pattern[section] = pattern;
    return pattern;
}

// decomp2: fn_2_19510, fn_2_19850: every 20 of scroll the next row of bananas, or the drop in 15
void step_sections2(Roll2Player& roll) {
    if (roll.scroll >= 520.0) {
        return;
    }
    int pattern = 0;
    if (static_cast<int>(roll.scroll) % 20 == 0) {
        roll.section = static_cast<int>(roll.scroll / 20.0f);
        roll.curr_section = roll.section;
        pattern = choose_pattern(roll, roll.section);
    } else {
        roll.section = 0;
    }
    if (pattern == -1) {
        place_drop(roll);
        return;
    }
    if (roll.section < 1 || roll.section >= 25) {
        return;
    }
    const int first = roll.section % 3 == 2 ? 60 : roll.section % 3 == 0 ? 0 : 30;
    const int set = pattern < 0 ? 0 : pattern > 36 ? 36 : pattern;
    for (int i = first; i < first + 30; ++i) {
        Roll2Item& item = roll.rows[i];
        if (item.state == 0) {
            continue;
        }
        item.state = 0;
        item.scale = 0.8f;
        item.timer = 0;
        item.pos = roll2_banana_sets[set][i - first];
        item.pos.x = static_cast<float>(item.pos.x - 0.25);
        item.pos.y += static_cast<float>(roll.section * 20 + 20);
    }
}

// decomp2: sr_touch
static bool touches(const Roll2Player& roll, Vec3 item, float item_size) {
    const double reach = item_size / 2.0 + roll.scale / 2.0;
    const float dx = item.x - roll.ball.x;
    const float dy = item.y - roll.ball.y - roll.scroll;
    const float dz = item.z - roll.ball.z;
    return square_root(dz * dz + (dx * dx + dy * dy)) < reach && item.y >= 1.1;
}

static void count_taken(Roll2Player& roll, int by) {
    if (roll.curr_section >= 0 && roll.curr_section < 25) {
        roll.section_hits[roll.curr_section] += by;
    }
}

// a taken one goes up the screen and left, to the counter
static void fly_to_counter(const Roll2Player& roll, Roll2Item& item, std::int8_t gone_from) {
    item.timer = static_cast<std::int16_t>(item.timer < 30000 ? item.timer + 1 : item.timer);
    if (item.timer >= 10) {
        if (item.pos.y - roll.scroll < 4.5) {
            item.pos.y = static_cast<float>(item.pos.y + 0.35);
        }
        if (item.pos.y - roll.scroll > 3.0 && item.pos.x > -6.8) {
            item.pos.x = static_cast<float>(item.pos.x - 0.4);
        }
    }
    if (item.pos.y - roll.scroll > 4.9 && item.pos.x < -6.9) {
        item.state = gone_from;
    }
}

// decomp2: fn_2_199B4, fn_2_19FC8
void take_bananas2(World& world, int player, Roll2Player& roll, Roll2Item* items, int count, int sound) {
    bool taken = false;
    for (int i = 0; i < count; ++i) {
        Roll2Item& item = items[i];
        if (item.state == 1 && touches(roll, item.pos, item.scale)) {
            taken = true;
            roll.bananas++;
            count_taken(roll, 1);
            roll.score++;
            item.state = 3;
        }
        if (item.state == 3 && item.pos.y > 1.0) {
            fly_to_counter(roll, item, 4);
        }
    }
    if (taken) {
        roll2_sound(world, player, sound);
    }
}

// decomp2: fn_2_1A658: the stars wander
void drift_stars2(Roll2Player& roll) {
    for (int i = 0; i < roll2_stars; ++i) {
        Roll2Item& item = roll.pickups[i];
        item.pos.x += static_cast<float>(0.1 * sine(static_cast<std::int16_t>(roll.steps << 8)));
        item.pos.y = static_cast<float>(item.pos.y + 0.1 * sine(static_cast<std::int16_t>(roll.steps << 10)));
    }
}

// decomp2: sr_grow
static void grow(float& scale, int t) {
    if (t >= 120 && scale < 3.0f) {
        scale = static_cast<float>(scale + 0.03);
    } else if (t <= 60) {
        scale = static_cast<float>(scale - 0.03);
    }
    scale = scale >= 3.0f ? 3.0f : scale <= 1.2f ? 1.2f : scale;
}

// decomp2: sr_power_update
static void power_up(World& world, int player, Roll2Player& roll) {
    const int t = roll.power;
    grow(roll.scale, t);
    roll.ring_on = static_cast<std::uint8_t>(t > 1 ? !roll.ring_on : 0);
    roll.sparkles_on = t > 1 ? 1 : 0;
    if (t == 15) {
        roll2_row(world, player, 0x1F); // SoundReq: row 31, BALL_SEPCM_13 (no id of its own)
    }
}

// decomp2: fn_2_1A740: a star is 360 steps of the big ball, a bunch 5 bananas
void take_pickups2(World& world, int player, Roll2Player& roll) {
    bool first = true;
    for (Roll2Item& item : roll.pickups) {
        if (item.state == 1) {
            if (roll.scroll > 5.0 && touches(roll, item.pos, 1.3f)) {
                if (item.type == 0) {
                    if (roll.power == 0) {
                        roll2_row(world, player, 0x1F); // SoundReq: row 31, BALL_SEPCM_13 (no id of its own)
                    }
                    roll.power += 360;
                    roll.stars++;
                    count_taken(roll, 1);
                } else {
                    roll2_sound(world, player, 0x39);
                    roll.bunches++;
                    count_taken(roll, 6);
                }
                roll.score += 10;
                item.state = 2;
            }
        } else if (item.state == 2) {
            if (item.type == 0 && first) {
                first = false;
                power_up(world, player, roll);
                roll.power = roll.power > 0 ? roll.power - 1 : 0;
                if (roll.power == 0) {
                    roll.scale = 1.2f;
                    item.state = 4;
                    first = true;
                }
            } else if (item.type == 1) {
                fly_to_counter(roll, item, 4);
            }
        }
    }
}

static void show_items(Roll2Player& roll, Roll2Item* items, int count) {
    for (int i = 0; i < count; ++i) {
        Roll2Item& item = items[i];
        if (item.pos.y < 3.0 + roll2_floor_edge + roll.scroll && item.state == 0) {
            item.state = 1;
        }
        if (item.state == 3 && item.pos.y > 1.0) {
            roll2_swell(item.scale, item.timer);
        }
    }
}

// decomp2: fn_2_19C98, fn_2_1A290, fn_2_1ABD8, fn_2_1B0A4's changes
void show_floor2(Roll2Player& roll) {
    show_items(roll, roll.rows, roll2_row_bananas);
    if (roll.scroll > 300.0 && roll.scroll < 360.0) {
        show_items(roll, roll.drop, roll2_drop_bananas);
    }
    for (Roll2Item& item : roll.pickups) {
        if (item.pos.y < roll2_floor_edge + roll.scroll && item.state == 0) {
            item.state = 1;
        }
        if (item.state != 4 && item.pos.y < roll.scroll - roll2_floor_edge && item.state != 2) {
            item.state = 4;
        }
        if (item.state == 2 && item.type == 0 && item.scale >= 0.0) {
            item.scale = static_cast<float>(item.scale - 0.0015);
        }
        if (item.state == 2 && item.type == 1) {
            item.scale = static_cast<float>(item.scale >= 0.0 ? item.scale - 0.01 : item.scale);
            item.scale = item.scale < 0.0 ? 0.0f : item.scale;
        }
    }
    if (roll.ring_on) {
        // decomp2: fn_2_17788's mode 6
        if (roll.power >= 120 && roll.ring_scale < 0.4) {
            roll.ring_scale = static_cast<float>(roll.ring_scale + 0.01);
        } else if (roll.power <= 60 && roll.ring_scale > 0.0) {
            roll.ring_scale = static_cast<float>(roll.ring_scale - 0.01);
        }
    }
}
