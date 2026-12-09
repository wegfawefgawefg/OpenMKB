// A scene's dialog windows: each SERIFU object opens one on a line of the chapter's dialog file,
// whose letters are typed out between the time marks in it. decomp2: dialog.c (dialog_tick,
// textbox_put_char, textbox_escape, textbox_next_time, textbox_tick, dialog_open, dialog_close),
// scnplay.c scn_dialog_start
#include "disc/big_endian.hpp"
#include "view/cutscene.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

// a number after a mark
static float number_at(const std::string& text, std::size_t at) {
    return static_cast<float>(std::atof(text.c_str() + at));
}

static std::size_t skip_number(const std::string& text, std::size_t at) {
    while (at < text.size() && ((text[at] >= '0' && text[at] <= '9') || text[at] == '.')) {
        ++at;
    }
    return at;
}

// the line of the dialog file of that name. decomp2: load_dialog_tbl, dialog_tbl_find
static bool find_line(const std::vector<std::uint8_t>& file, const std::string& name, CutsceneLine& out) {
    if (file.size() < 8) {
        return false;
    }
    const std::uint32_t count = be32(file, 0), list = be32(file, 4);
    const auto text_at = [&file](std::uint32_t at) {
        std::string text;
        for (; at < file.size() && file[at] != 0 && text.size() < 4096; ++at) {
            text.push_back(static_cast<char>(file[at]));
        }
        return text;
    };
    for (std::uint32_t i = 0; i < count && i < 4096 && list + 4 * i + 4 <= file.size(); ++i) {
        const std::uint32_t at = be32(file, list + 4 * i);
        if (at + 0x30 > file.size() || text_at(be32(file, at)) != name) {
            continue;
        }
        out.style = be16(file, at + 6);
        out.at_speaker = be16(file, at + 8);
        out.x = static_cast<std::int16_t>(be16(file, at + 0xA));
        out.y = static_cast<std::int16_t>(be16(file, at + 0xC));
        out.tail = be16(file, at + 0x10);
        out.tail_reach = be_float(file, at + 0x14);
        out.swings = be16(file, at + 0x1C);
        out.open_mode = be16(file, at + 0x18);
        out.close_mode = be16(file, at + 0x1A);
        out.width = be16(file, at + 0x1E);
        out.lines = be16(file, at + 0x20) == 0 ? 3 : be16(file, at + 0x20);
        out.wide = be_float(file, at + 0x24);
        out.high = be_float(file, at + 0x28);
        out.text = text_at(be32(file, at + 0x2C));
        return true;
    }
    return false;
}

// decomp2: textbox_next_time: the next mark's time, and how many letters come before it
static void next_mark(CutsceneLine& line) {
    const std::string& text = line.text;
    int letters = 0;
    for (std::size_t at = line.next; at < text.size();) {
        if (text[at] == '\\' && at + 1 < text.size()) {
            if (text[at + 1] == 't') {
                line.next_time = number_at(text, at + 2);
                break;
            }
            at = text[at + 1] == 'l' ? at + 2 : skip_number(text, at + 2);
        } else if (text[at] == '\n') {
            ++at;
        } else {
            ++letters;
            at += static_cast<unsigned char>(text[at]) & 0x80 ? 2 : 1;
        }
    }
    line.left = letters;
    if (letters == 0) {
        line.time = line.next_time;
    }
}

// decomp2: textbox_put_char, textbox_escape
static void put_letter(CutsceneLine& line) {
    const std::string& text = line.text;
    if (line.left == 0) {
        next_mark(line);
    }
    if (line.next >= text.size()) {
        return;
    }
    const char c = text[line.next];
    if (c == '\\' && line.next + 1 < text.size()) {
        const char mark = text[line.next + 1];
        const std::size_t after = mark == 'l' ? line.next + 2 : skip_number(text, line.next + 2);
        if (mark == 'c') {
            line.colour = std::atoi(text.c_str() + line.next + 2);
            line.colour = line.colour > 8 ? 8 : line.colour;
        } else if (mark == 'p') {
            line.pop = std::atoi(text.c_str() + line.next + 2);
        } else if (mark == 'l') {
            line.letters.clear(); // decomp2: textbox_clear
            line.line = line.top_line = 0;
            line.scroll = 0;
        }
        line.next = after;
        return;
    }
    if (c == '\n') {
        line.line += 1;
        line.next += 1;
        return;
    }
    const std::size_t size = static_cast<unsigned char>(c) & 0x80 ? 2 : 1;
    CutsceneLetter& letter = line.letters.emplace_back();
    letter.glyph = text.substr(line.next, size);
    letter.line = line.line;
    letter.colour = line.colour;
    letter.scale = line.pop == 1 ? 0.25f : line.pop == 2 ? 2.0f : 1.0f;
    line.next += size;
    const int n = line.left - 1;
    if (n > 0) {
        line.time += (line.next_time - line.time) / static_cast<float>(n + 1);
        line.left = n;
    } else {
        line.left = 0;
        line.time = line.next_time;
    }
}

// where windows must stay on the 640x480 screen, and its middle. decomp2: dialogScreenRect
static constexpr float screen_left = 16, screen_top = 16, screen_right = 624, screen_bottom = 464;
static constexpr float screen_middle_x = 320, screen_middle_y = 240;

// a point outside the box brought in along the line to the middle. decomp2: dialog.c CLAMP_POINT
static void clamp_point(Vec3& p, float left, float top, float right, float bottom) {
    const float cx = screen_middle_x, cy = screen_middle_y;
    if (p.x < left) {
        p.y = cy + (left - cx) / (p.x - cx) * (p.y - cy);
        p.x = left;
    } else if (p.x > right) {
        p.y = cy + (right - cx) / (p.x - cx) * (p.y - cy);
        p.x = right;
    }
    if (p.y < top) {
        p.x = cx + (top - cy) / (p.y - cy) * (p.x - cx);
        p.y = top;
    } else if (p.y > bottom) {
        p.x = cx + (bottom - cy) / (p.y - cy) * (p.x - cx);
        p.y = bottom;
    }
}

static float turn_radians(int angle) {
    return static_cast<float>(static_cast<std::int16_t>(angle)) * (3.14159265f / 32768);
}

// the window follows its speaker, its tail reaches for the head, and it swings. decomp2: dialog_tick
static void follow_speaker(CutsceneLine& line) {
    const float half_w = 0.5f * line.box_width * line.scale_x;
    const float half_h = 0.5f * 28.0f * static_cast<float>(line.lines) * line.scale_y;
    const Vec3 last_target = line.target, last_pos = line.pos;
    bool seen = line.head_seen;
    Vec3 head = {line.head_x, line.head_y, 0};
    if (line.tail == 0) {
        line.target = line.pos;
        line.tail_shown = false;
    } else if (!seen) {
        line.tail_shown = false;
        line.target = line.pos;
    } else {
        line.tail_shown = true;
        clamp_point(head, screen_left, screen_top, screen_right, screen_bottom);
        line.target.x += 0.4f * (head.x - line.target.x);
        line.target.y += 0.4f * (head.y - line.target.y);
        Vec3 tip = {0, 0, 0};
        if (half_w != 0 || half_h != 0) {
            // the head in the window's own turned frame, cut at its edge, then out by the tail's reach
            const float a = turn_radians(line.angle), c = std::cos(a), s = std::sin(a);
            const float dx = head.x - line.pos.x, dy = head.y - line.pos.y;
            tip = {c * dx + s * dy, -s * dx + c * dy, 0};
            Vec3 v = tip;
            const float far = std::sqrt(v.x * v.x + v.y * v.y);
            bool cut = false;
            if (v.x < -half_w || v.x > half_w) {
                const float edge = v.x < 0 ? -half_w : half_w;
                v.y *= edge / v.x;
                v.x = edge;
                cut = true;
            }
            if (v.y < -half_h || v.y > half_h) {
                const float edge = v.y < 0 ? -half_h : half_h;
                v.x *= edge / v.y;
                v.y = edge;
                cut = true;
            }
            if (cut) {
                const float near = std::sqrt(v.x * v.x + v.y * v.y);
                if (near > 0 && far - near > line.tail_reach) {
                    const float k = (near + line.tail_reach) / near;
                    tip = {v.x * k, v.y * k, 0};
                }
            }
        }
        line.tail_tip.x += 0.3f * (tip.x - line.tail_tip.x);
        line.tail_tip.y += 0.3f * (tip.y - line.tail_tip.y);
    }
    if (line.at_speaker == 1) {
        Vec3 want = seen ? Vec3{line.target.x + static_cast<float>(line.x), line.target.y + static_cast<float>(line.y), 0}
                         : line.pos;
        clamp_point(want, screen_left + half_w, screen_top + half_h, screen_right - half_w, screen_bottom - half_h);
        line.pos.x += 0.15f * (want.x - line.pos.x);
        line.pos.y += 0.15f * (want.y - line.pos.y);
    }
    if (line.swings == 1 && seen) {
        // the turn between where the head was from the window and where it is now
        const float ax = last_target.x - last_pos.x, ay = last_target.y - last_pos.y;
        const float bx = line.target.x - line.pos.x, by = line.target.y - line.pos.y;
        const float la = std::sqrt(ax * ax + ay * ay), lb = std::sqrt(bx * bx + by * by);
        const float t = la > 0 && lb > 0 ? std::clamp((ax * bx + ay * by) / (la * lb), -1.0f, 1.0f) : 1.0f;
        const int angle = static_cast<int>(std::atan2(std::sqrt(1 - t * t), t) * (32768 / 3.14159265f));
        line.swing = static_cast<std::int16_t>(line.swing + static_cast<int>(0.125f * static_cast<float>(angle)));
    }
    line.swing = static_cast<std::int16_t>(line.swing + static_cast<std::int16_t>(1024 * std::sin(-turn_radians(line.angle))));
    line.swing = static_cast<std::int16_t>(0.92f * static_cast<float>(line.swing));
    line.angle = static_cast<std::int16_t>(line.angle + line.swing);
}

// a step of a window. decomp2: dialog_tick, textbox_tick
static void step_line(CutsceneLine& line) {
    if (line.open) {
        line.scale_x += 0.1f * (line.wide - line.scale_x);
        line.scale_y += 0.1f * (line.high - line.scale_y);
    } else {
        line.scale_x += 0.15f * (-0.01f - line.scale_x);
        line.scale_y += 0.15f * (-0.01f - line.scale_y);
    }
    line.scale2 += 0.1f * (1 - line.scale2);
    line.timer += 1;
    if (line.time < static_cast<float>(line.timer) / 60) {
        put_letter(line);
    }
    follow_speaker(line);
    if (line.line - static_cast<int>(line.scroll) >= line.lines) {
        line.top_line = line.line - line.lines + 1;
    }
    if (static_cast<float>(line.top_line) > line.scroll) {
        line.scroll = std::min(line.scroll + 2.0f / 15.0f, static_cast<float>(line.top_line));
    }
    for (CutsceneLetter& letter : line.letters) {
        letter.scale = letter.scale < 1 ? std::min(letter.scale + 0.2f, 1.0f) : std::max(letter.scale - 0.2f, 1.0f);
    }
}

// another line in place of this one, by the variant mask. decomp2: scn_dialog_variant, dialogVariants
static std::string variant_line(const std::string& name, unsigned variants) {
    struct Swap {
        int from, to;
        unsigned mask;
    };
    static constexpr Swap swaps[] = {
        {123, 165, 2}, {125, 166, 2}, {127, 167, 2}, {129, 168, 2}, {131, 165, 2}, {133, 166, 2}, {135, 167, 2},
        {137, 168, 2}, {139, 165, 2}, {141, 166, 2}, {143, 167, 2}, {145, 168, 2}, {147, 169, 4}, {148, 170, 4},
        {149, 171, 4}, {150, 172, 4}, {123, 156, 1}, {124, 157, 1}, {125, 158, 1}, {126, 159, 1}, {127, 160, 1},
        {128, 161, 1}, {129, 162, 1}, {130, 163, 1}, {131, 156, 1}, {132, 157, 1}, {133, 158, 1}, {134, 159, 1},
        {135, 160, 1}, {136, 161, 1}, {137, 162, 1}, {138, 163, 1}, {139, 156, 1}, {140, 157, 1}, {141, 158, 1},
        {142, 159, 1}, {143, 160, 1}, {144, 161, 1}, {145, 162, 1}, {146, 163, 1}, {147, 156, 1}, {148, 158, 1},
        {149, 160, 1}, {150, 162, 1}, {151, 164, 1}, {152, 157, 1}, {153, 159, 1}, {154, 161, 1}, {155, 163, 1},
    };
    for (const Swap& swap : swaps) {
        if ((swap.mask & variants) && name == std::to_string(swap.from)) {
            return std::to_string(swap.to);
        }
    }
    return name;
}

void step_cutscene_lines(Cutscene& cutscene) {
    const SceneDef& def = cutscene_scene(cutscene);
    for (std::size_t i = 0; i < def.objects.size(); ++i) {
        const SceneObject& object = def.objects[i];
        const CutsceneObject& made = cutscene.objects[i];
        if (object.kind != SceneObjectKind::dialog) {
            continue;
        }
        if (made.flags & 2) {
            // decomp2: scn_dialog_start (in ours no lives are lost: the plain lines)
            const bool said = object.name.starts_with("SARU");
            CutsceneLine line;
            line.object = static_cast<int>(i);
            line.speaker = said ? made.link : -1;
            if (find_line(cutscene.dialog, variant_line(object.name.substr(said ? 4 : 6), cutscene.variants), line)) {
                // decomp2: dialog_set_line, dialog_open (a window at the speaker starts where its head is)
                line.scale_x = line.open_mode == 0 ? line.wide : 0;
                line.scale_y = line.open_mode == 0 ? line.high : 0;
                line.scale2 = line.open_mode == 0 ? 1 : 0;
                line.pos = {static_cast<float>(line.x), static_cast<float>(line.y), 0};
                if (line.at_speaker == 1) {
                    const auto had = std::find_if(cutscene.lines.begin(), cutscene.lines.end(),
                                                  [&](const CutsceneLine& one) { return one.object == line.object; });
                    line.pos = had != cutscene.lines.end() ? had->pos : Vec3{screen_middle_x, screen_middle_y, 0};
                }
                clamp_point(line.pos, screen_left, screen_top, screen_right, screen_bottom);
                line.target = line.pos;
                std::erase_if(cutscene.lines, [&](const CutsceneLine& had) { return had.object == line.object; });
                cutscene.lines.push_back(std::move(line));
            }
        } else if (made.flags & 4) {
            // decomp2: dialog_close
            for (CutsceneLine& line : cutscene.lines) {
                if (line.object == static_cast<int>(i)) {
                    line.open = false;
                    if (line.close_mode == 0) {
                        line.scale_x = line.scale_y = line.scale2 = 0;
                    }
                }
            }
        }
    }
    for (CutsceneLine& line : cutscene.lines) {
        step_line(line);
    }
}
