// Game 1's text box, and game 2's like it. decomp: textbox.c; decomp2: textbox.c
#include "screens/speech_box.hpp"
#include "screens/text.hpp"

#include <algorithm>
#include <cmath>

static constexpr float cell = 24; // TEXTBOX_FONT_SIZE

// the length of a code at the front, 0 for a letter. decomp: parse_char_sequence
static std::size_t code_length(std::string_view text) {
    if (text.starts_with("a/") || text.starts_with("p/") || text.starts_with("b/") || text.starts_with("/b") ||
        text.starts_with("h/") || text.starts_with("k/")) {
        return 2;
    }
    if (text.starts_with("c/0x") && text.size() >= 11 && text[10] == '/') {
        return 11;
    }
    if (text.size() >= 3 && text[0] == 'z' && text[2] == '/') {
        return 3;
    }
    return 0;
}

static int letter_count(std::string_view text) {
    int count = 0;
    while (!text.empty()) {
        const std::size_t code = code_length(text);
        text.remove_prefix(code > 0 ? code : 1);
        count += code > 0 ? 0 : 1;
    }
    return count;
}

// the line as far as `letters`, its codes kept
static std::string first_letters(std::string_view text, int letters) {
    std::string out;
    while (!text.empty()) {
        const std::size_t code = code_length(text);
        if (code == 0 && letters-- <= 0) {
            break;
        }
        const std::size_t take = code > 0 ? code : 1;
        out += text.substr(0, take);
        text.remove_prefix(take);
    }
    return out;
}

int speech_typed(std::span<const std::string> lines, int steps, int each) {
    const std::size_t count = std::min<std::size_t>(lines.size(), 8);
    int typed[8] = {}, length[8] = {};
    bool typing[8] = {};
    for (std::size_t i = 0; i < count; ++i) {
        length[i] = letter_count(lines[i]);
        typing[i] = true;
    }
    for (int step = 0; step < steps; ++step) {
        for (std::size_t i = 0; i < count; ++i) {
            if (typing[i] && (i == 0 || !typing[i - 1])) {
                typed[i] += each;
            }
            if (typing[i] && typed[i] >= length[i]) {
                typing[i] = false;
            }
        }
    }
    int all = 0;
    for (std::size_t i = 0; i < count; ++i) {
        all += std::min(typed[i], length[i]);
    }
    return all;
}

static void draw_box_parts(Canvas& canvas, const SpeechBox& box);

void draw_speech_box(Canvas& canvas, const SpeechBox& box) {
    if (box.phase == SpeechPhase::none || box.lines.empty()) {
        return;
    }
    // the frame, tail and letters grow as one about the box (under Zoom::corners its right end and
    // the letters went to different thirds' corners)
    const float kept_x = canvas.group_x, kept_y = canvas.group_y;
    canvas.group_x = kept_x >= 0 ? kept_x : box.x;
    canvas.group_y = kept_y >= 0 ? kept_y : box.y;
    draw_box_parts(canvas, box);
    canvas.group_x = kept_x;
    canvas.group_y = kept_y;
}

static void draw_box_parts(Canvas& canvas, const SpeechBox& box) {
    const Font pieces = box.two ? (box.spiky ? Font::box2_spiky : Font::box2) : box.spiky ? Font::box_spiky : Font::box_round;
    const Font font = box.two ? Font::text2 : Font::text;
    float room = box.width;
    for (const std::string& line : box.lines) {
        room = box.width > 0 ? room : std::max(room, text_width(font, line));
    }
    // our fonts' letters are as wide as their ink, the originals' had room at their sides: a little
    // room each side keeps the first and last letters off the frame's round ends
    static constexpr float side = 6;
    const float width = room + 2 * side;
    const auto rows = static_cast<float>(box.rows);

    // how big the box is
    float t = std::clamp(box.steps / 30, 0.0f, 1.0f);
    float wide = 1, high = 1, alpha = 1;
    if (box.phase == SpeechPhase::opening) {
        wide = t < 0.5f ? t * 2 : 1;
        high = t < 0.5f ? 0.1f : (t - 0.5f) * 1.8f + 0.1f;
        alpha = t < 0.5f ? t * 2 : 1;
    } else if (box.phase == SpeechPhase::closing && t > 0.5f) {
        t = (t - 0.5f) * 2;
        wide = t < 0.5f ? 1 : t * 2;
        high = t < 0.5f ? (1 - t) * 1.8f + 0.1f : 0.1f;
        alpha = 1 - t;
    }
    const float text_x = box.x - width * 0.5f;
    // CENTER_UP: the box hangs under y, the tail's tip about 18 over it
    const float text_y = box.plain ? box.y - 12 - (rows - 1) * cell * 0.5f
                         : box.up  ? box.y + 30
                                   : box.y - 42 - (rows - 1) * cell;
    const float x = text_x + 0.5f * (1 - wide) * (cell * 2 + width);
    const float y = text_y + 0.5f * (cell * (1 - high) * rows);

    // the frame, a row of three pieces at a time, the middle one stretched over the letters
    // TEXTBOX_STYLE_THIN_BORDER: the edges half as thick
    const float edge = box.thin ? cell * 0.5f : cell;
    const float edge_scale = box.thin ? 0.5f : 1.0f;
    for (int row = -1; row <= box.rows; ++row) {
        const char left = row == -1 ? 1 : row == box.rows ? 11 : 6;
        Look look;
        look.y = y - edge + (row == -1 ? 0 : edge * high + static_cast<float>(row) * cell * high);
        look.scale_x = wide * edge_scale;
        look.scale_y = high * (row == -1 || row == box.rows ? edge_scale : 1.0f);
        look.colour.a = alpha;
        look.x = x - edge;
        draw_text(canvas, pieces, std::string(1, left), look);
        look.x = x - edge + edge * wide;
        look.scale_x = wide * width / cell;
        if (box.spiky && (row == -1 || row == box.rows) && width >= cell) {
            // the spikes whole: as many pieces as fit, each a little wider. decomp: draw_textbox
            const float pieces_across = std::floor(width / cell);
            look.scale_x = wide * width / pieces_across / cell;
            for (int i = 0; i < static_cast<int>(pieces_across); ++i) {
                draw_text(canvas, pieces, std::string(1, static_cast<char>(left + 1)), look);
                look.x += wide * width / pieces_across;
            }
        } else {
            draw_text(canvas, pieces, std::string(1, static_cast<char>(left + 1)), look);
        }
        look.x = x - edge + edge * wide + width * wide;
        look.scale_x = wide * edge_scale;
        draw_text(canvas, pieces, std::string(1, static_cast<char>(left + 2)), look);
    }

    // the tail fades in with the letters and out before them
    const float tail = box.phase == SpeechPhase::closing ? 1 - box.steps / 15
                       : box.phase == SpeechPhase::shown ? box.steps / 15
                                                         : 0;
    Look look;
    look.x = x + width * 0.5f - 10;
    look.y = box.up ? y - cell : y + rows * cell;
    look.scale_x = wide;
    look.scale_y = high;
    look.colour.a = std::clamp(tail, 0.0f, 1.0f);
    if (!box.plain) {
        draw_text(canvas, pieces, box.up ? "\x10" : "\x15", look); // the up arrow, or the down one
    }
    if (box.phase == SpeechPhase::opening) {
        return;
    }

    // the letters, squeezed to the box's width
    const float fade = box.phase == SpeechPhase::closing ? std::max(1 - box.steps / 15, 0.0f) : 1;
    int typed = box.typed;
    for (std::size_t row = 0; row < box.lines.size(); ++row) {
        const std::string& line = box.lines[row];
        const int length = letter_count(line);
        const int shown = typed < 0 ? length : std::min(typed, length);
        typed = typed < 0 ? typed : typed - shown;
        Look letters;
        letters.x = text_x + side;
        letters.y = text_y + static_cast<float>(row) * cell - box.scroll;
        letters.scale_x = std::min(room / std::max(text_width(font, line), 1.0f), 1.0f);
        // decomp: draw_textbox: while it scrolls the first row is gone in 8 steps
        const float going = row == 0 && box.scroll > 0 ? std::max(1 - box.scroll / 1.5f * 0.14f, 0.0f) : 1;
        letters.colour = {0, 0, 0, fade * going};
        draw_text(canvas, font, first_letters(line, shown), letters);
    }
}
