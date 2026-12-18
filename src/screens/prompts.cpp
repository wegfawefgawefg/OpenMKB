#include "screens/prompts.hpp"

#include "screens/glyphs.hpp"
#include "screens/ui.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>

static constexpr float key_words = 0.55f;  // a key's name, of Font::text
static constexpr float glyph_height = 30;  // in words of scale 1, over the letters: a button reads as one
static constexpr float shadow_alpha = 0.45f;

// what is drawn for a control: a picture, a key with its name, or the four keys of the stick
enum class PieceKind : std::uint8_t { none, picture, key, keys };
struct Piece {
    PieceKind kind = PieceKind::none;
    GlyphCell cell = GlyphCell::other;
    std::string name;     // Kind::key
    std::string four[4];  // Kind::keys: up, left, down, right
};

static PadKind seat_kind(const Canvas& canvas, int seat) {
    return canvas.prompts ? canvas.prompts->seats[static_cast<std::size_t>(seat & 3)] : PadKind::keyboard;
}

// a face button by what is printed on it
static GlyphCell face_cell(PadKind kind, SDL_GamepadButtonLabel label, int button) {
    switch (kind) {
    case PadKind::gamecube:
        switch (label) {
        case SDL_GAMEPAD_BUTTON_LABEL_A: return GlyphCell::gc_a;
        case SDL_GAMEPAD_BUTTON_LABEL_B: return GlyphCell::gc_b;
        case SDL_GAMEPAD_BUTTON_LABEL_X: return GlyphCell::gc_x;
        case SDL_GAMEPAD_BUTTON_LABEL_Y: return GlyphCell::gc_y;
        default: break;
        }
        break;
    case PadKind::xbox:
        switch (label) {
        case SDL_GAMEPAD_BUTTON_LABEL_A: return GlyphCell::xb_a;
        case SDL_GAMEPAD_BUTTON_LABEL_B: return GlyphCell::xb_b;
        case SDL_GAMEPAD_BUTTON_LABEL_X: return GlyphCell::xb_x;
        case SDL_GAMEPAD_BUTTON_LABEL_Y: return GlyphCell::xb_y;
        default: break;
        }
        break;
    case PadKind::playstation:
    case PadKind::playstation5:
        switch (label) {
        case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return GlyphCell::ps_cross;
        case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return GlyphCell::ps_circle;
        case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return GlyphCell::ps_square;
        case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return GlyphCell::ps_triangle;
        default: break;
        }
        break;
    case PadKind::nintendo:
        switch (label) {
        case SDL_GAMEPAD_BUTTON_LABEL_A: return GlyphCell::nt_a;
        case SDL_GAMEPAD_BUTTON_LABEL_B: return GlyphCell::nt_b;
        case SDL_GAMEPAD_BUTTON_LABEL_X: return GlyphCell::nt_x;
        case SDL_GAMEPAD_BUTTON_LABEL_Y: return GlyphCell::nt_y;
        default: break;
        }
        break;
    case PadKind::steam_deck:
        switch (label) {
        case SDL_GAMEPAD_BUTTON_LABEL_A: return GlyphCell::dk_a;
        case SDL_GAMEPAD_BUTTON_LABEL_B: return GlyphCell::dk_b;
        case SDL_GAMEPAD_BUTTON_LABEL_X: return GlyphCell::dk_x;
        case SDL_GAMEPAD_BUTTON_LABEL_Y: return GlyphCell::dk_y;
        default: break;
        }
        break;
    case PadKind::keyboard:
    case PadKind::generic:
        break;
    }
    // nothing printed we know: where it is
    static constexpr GlyphCell places[4] = {GlyphCell::gen_south, GlyphCell::gen_east, GlyphCell::gen_west,
                                            GlyphCell::gen_north};
    return places[button & 3];
}

// one of each kind's: GameCube, Xbox, PlayStation, PS5, Nintendo, Deck, generic
static GlyphCell by_kind(PadKind kind, GlyphCell gc, GlyphCell xb, GlyphCell ps, GlyphCell ps5, GlyphCell nt,
                         GlyphCell dk, GlyphCell gen) {
    switch (kind) {
    case PadKind::gamecube: return gc;
    case PadKind::xbox: return xb;
    case PadKind::playstation: return ps;
    case PadKind::playstation5: return ps5;
    case PadKind::nintendo: return nt;
    case PadKind::steam_deck: return dk;
    case PadKind::keyboard:
    case PadKind::generic: break;
    }
    return gen;
}

static GlyphCell pad_cell(const Canvas& canvas, int seat, int button) {
    // a seat on the keys is shown the first pad's
    const bool keys = seat_kind(canvas, seat) == PadKind::keyboard && canvas.prompts;
    const PadKind kind = keys ? canvas.prompts->first_pad : seat_kind(canvas, seat);
    using G = GlyphCell;
    switch (button) {
    case SDL_GAMEPAD_BUTTON_SOUTH:
    case SDL_GAMEPAD_BUTTON_EAST:
    case SDL_GAMEPAD_BUTTON_WEST:
    case SDL_GAMEPAD_BUTTON_NORTH: {
        const auto at = static_cast<std::size_t>(button);
        const std::uint8_t label = !canvas.prompts ? 0
                                   : keys          ? canvas.prompts->first_faces[at]
                                                   : canvas.prompts->faces[static_cast<std::size_t>(seat & 3)][at];
        return face_cell(kind, static_cast<SDL_GamepadButtonLabel>(label), button);
    }
    case SDL_GAMEPAD_BUTTON_BACK:
        return by_kind(kind, G::gc_z, G::xb_view, G::ps_share, G::ps_create, G::nt_minus, G::dk_view, G::gen_back);
    case SDL_GAMEPAD_BUTTON_START:
        return by_kind(kind, G::gc_start, G::xb_menu, G::ps_options, G::ps_options, G::nt_plus, G::dk_menu,
                       G::gen_start);
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
        return by_kind(kind, G::gc_l, G::xb_lb, G::ps_l1, G::ps_l1, G::nt_l, G::dk_l1, G::gen_l1);
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
        return by_kind(kind, G::gc_r, G::xb_rb, G::ps_r1, G::ps_r1, G::nt_r, G::dk_r1, G::gen_r1);
    case SDL_GAMEPAD_BUTTON_LEFT_STICK:
        return G::stick_left_press;
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK:
        return G::stick_right_press;
    case SDL_GAMEPAD_BUTTON_DPAD_UP:
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
        return kind == PadKind::gamecube ? G::gc_dpad : G::dpad;
    case SDL_GAMEPAD_BUTTON_GUIDE:
        return G::home;
    case SDL_GAMEPAD_BUTTON_TOUCHPAD:
        return kind == PadKind::playstation || kind == PadKind::playstation5 ? G::ps_touchpad : G::other;
    default:
        return G::other;
    }
}

// SDL's key names, as short as a key's top has room for
static std::string key_name(int scancode) {
    std::string name = SDL_GetScancodeName(static_cast<SDL_Scancode>(scancode));
    static constexpr std::pair<const char*, const char*> shorter[] = {
        {"Return", "Enter"},      {"Escape", "Esc"},        {"Left Shift", "Shift"}, {"Right Shift", "Shift"},
        {"Left Ctrl", "Ctrl"},    {"Right Ctrl", "Ctrl"},   {"Left Alt", "Alt"},     {"Right Alt", "Alt"},
        {"Backspace", "Back"},    {"Keypad Enter", "Enter"}, {"CapsLock", "Caps"},
    };
    for (const auto& [from, to] : shorter) {
        if (name == from) {
            return to;
        }
    }
    return name.empty() ? "?" : name;
}

static Piece piece_of(const Canvas& canvas, int seat, Control control) {
    Piece piece;
    switch (control.kind) {
    case ControlKind::none:
        break;
    case ControlKind::pad_button:
        piece.kind = PieceKind::picture;
        piece.cell = pad_cell(canvas, seat, control.code);
        break;
    case ControlKind::pad_stick:
        piece.kind = PieceKind::picture;
        piece.cell = seat_kind(canvas, seat) == PadKind::gamecube ? GlyphCell::gc_stick : GlyphCell::stick;
        break;
    case ControlKind::look_stick:
        piece.kind = PieceKind::picture;
        piece.cell = seat_kind(canvas, seat) == PadKind::gamecube ? GlyphCell::gc_c_stick : GlyphCell::stick_right_press;
        break;
    case ControlKind::mouse:
        piece.kind = PieceKind::picture;
        piece.cell = GlyphCell::mouse;
        break;
    case ControlKind::key:
        piece.kind = PieceKind::key;
        piece.name = key_name(control.code);
        break;
    case ControlKind::key_stick: {
        piece.kind = PieceKind::keys;
        static constexpr int order[4] = {0, 2, 1, 3}; // up, left, down, right
        for (int i = 0; i < 4; ++i) {
            const int key = canvas.prompts && canvas.prompts->settings
                                ? canvas.prompts->settings->bindings.key_stick_wasd[static_cast<std::size_t>(order[i])]
                                : -1;
            piece.four[i] = key >= 0 ? key_name(key).substr(0, 1) : "";
        }
        break;
    }
    }
    return piece;
}

// at scale 1, 24 high
static float piece_width(const Piece& piece) {
    switch (piece.kind) {
    case PieceKind::none:
        return 0;
    case PieceKind::picture:
        return glyph_width(piece.cell);
    case PieceKind::key:
        return std::max(24.0f, text_width(Font::text, piece.name) * key_words + 12);
    case PieceKind::keys:
        return 37;
    }
    return 0;
}

// a key's top, `width` across, stretched from the middle so its corners stay round
static void draw_key(Canvas& canvas, float left, float top, float width, float height, const Look& look) {
    const Part whole = glyph_part(GlyphCell::keycap);
    const float px = whole.width / 24; // pixels a unit
    const float side = 8 * height / 24; // of the cap's corners, drawn
    const Part left_part = {whole.x, whole.y, 8 * px, whole.height};
    const Part middle_part = {whole.x + 8 * px, whole.y, 8 * px, whole.height};
    const Part right_part = {whole.x + 16 * px, whole.y, 8 * px, whole.height};
    draw_quad(canvas, bmp_glyphs, left_part, left, top, side, height, look);
    draw_quad(canvas, bmp_glyphs, middle_part, left + side, top, std::max(width - 2 * side, 0.0f), height, look);
    draw_quad(canvas, bmp_glyphs, right_part, left + width - side, top, side, height, look);
}

static void draw_key_name(Canvas& canvas, const std::string& name, float middle_x, float middle_y, float scale,
                          float most, float alpha) {
    const float width = text_width(Font::text, name) * scale;
    const float squeeze = width > most ? most / width : 1;
    Look look;
    look.x = middle_x;
    look.y = middle_y + scale; // the letters sit a little high in their cells
    look.align = Align::centre;
    look.scale_x = scale * squeeze;
    look.scale_y = scale;
    look.colour = {0.08f, 0.08f, 0.08f, alpha};
    draw_text(canvas, Font::text, name, look);
}

// its top left at left, top (relative to look.x, look.y), `size` the units' scale
static void draw_piece(Canvas& canvas, const Piece& piece, float left, float top, float size, const Look& look) {
    const float height = 24 * size;
    switch (piece.kind) {
    case PieceKind::none:
        return;
    case PieceKind::picture:
        draw_quad(canvas, bmp_glyphs, glyph_part(piece.cell), left, top, glyph_width(piece.cell) * size, height, look);
        return;
    case PieceKind::key: {
        const float width = piece_width(piece) * size;
        draw_key(canvas, left, top, width, height, look);
        if (look.colour.r > 0.5f) { // not the shadow
            draw_key_name(canvas, piece.name, look.x + left + width / 2, look.y + top + height / 2, key_words * size,
                          width - 8 * size, look.colour.a);
        }
        return;
    }
    case PieceKind::keys: {
        // W over A S D
        const float cap = 12.5f * size;
        const float at[4][2] = {{12.25f, 0}, {0, 11.5f}, {12.25f, 11.5f}, {24.5f, 11.5f}};
        for (int i = 0; i < 4; ++i) {
            const float x = left + at[i][0] * size, y = top + at[i][1] * size;
            draw_key(canvas, x, y, cap, cap, look);
            if (look.colour.r > 0.5f) {
                draw_key_name(canvas, piece.four[i], look.x + x + cap / 2, look.y + y + cap / 2, 0.33f * size, cap,
                              look.colour.a);
            }
        }
        return;
    }
    }
}

// with a soft shadow down and right, as the words have
static void draw_piece_shadowed(Canvas& canvas, const Piece& piece, float left, float top, float size, const Look& look) {
    Look shadow = look;
    shadow.colour = {0, 0, 0, look.colour.a * shadow_alpha};
    draw_piece(canvas, piece, left + 2 * size, top + 2 * size, size, shadow);
    Look own = look;
    own.colour = {1, 1, 1, look.colour.a};
    draw_piece(canvas, piece, left, top, size, own);
}

float prompt_width(const Canvas& canvas, int seat, Action action) {
    if (!canvas.prompts) {
        return 0;
    }
    return piece_width(piece_of(canvas, seat, action_control(*canvas.prompts, seat, action)));
}

void draw_prompt(Canvas& canvas, int seat, Action action, const Look& look) {
    if (!canvas.prompts) {
        return;
    }
    const Piece piece = piece_of(canvas, seat, action_control(*canvas.prompts, seat, action));
    const float size = look.scale_y;
    const float width = piece_width(piece) * size, height = 24 * size;
    draw_piece_shadowed(canvas, piece, align_x(look.align, width), align_y(look.align, height), size, look);
}

// ---------------------------------------------------------------- words with prompts in them

static Control token_control(const Canvas& canvas, int seat, std::string_view name) {
    if (name.starts_with("pad:")) {
        return {ControlKind::pad_button, std::atoi(std::string(name.substr(4)).c_str())};
    }
    if (name.starts_with("key:")) {
        return {ControlKind::key, std::atoi(std::string(name.substr(4)).c_str())};
    }
    static constexpr std::pair<std::string_view, Action> actions[] = {
        {"accept", Action::accept}, {"back", Action::back},           {"pause", Action::pause},
        {"retry", Action::retry},   {"move", Action::move},           {"spin_left", Action::spin_left},
        {"spin_right", Action::spin_right}, {"look", Action::look},     {"watch", Action::watch},
    };
    for (const auto& [word, action] : actions) {
        if (name == word && canvas.prompts) {
            return action_control(*canvas.prompts, seat, action);
        }
    }
    return {};
}

// the words and pictures in turn; a picture's piece, or the words
struct Segment {
    std::string_view words;
    Piece piece;
    float width; // at scale 1
};

static std::vector<Segment> segments_of(const Canvas& canvas, int seat, std::string_view text) {
    std::vector<Segment> segments;
    while (!text.empty()) {
        const std::size_t open = text.find('{');
        const std::size_t close = open == std::string_view::npos ? open : text.find('}', open);
        if (close == std::string_view::npos) {
            segments.push_back({text, {}, text_width(Font::text, text)});
            break;
        }
        if (open > 0) {
            const std::string_view words = text.substr(0, open);
            segments.push_back({words, {}, text_width(Font::text, words)});
        }
        Segment picture{{}, piece_of(canvas, seat, token_control(canvas, seat, text.substr(open + 1, close - open - 1))), 0};
        picture.width = piece_width(picture.piece) * glyph_height / 24 + 2;
        segments.push_back(picture);
        text.remove_prefix(close + 1);
    }
    return segments;
}

float prompt_words_width(const Canvas& canvas, int seat, std::string_view text, float scale) {
    float width = 0;
    for (const Segment& segment : segments_of(canvas, seat, text)) {
        width += segment.width;
    }
    return width * scale;
}

void draw_prompt_words(Canvas& canvas, int seat, std::string_view text, float x, float y, Align align,
                       Colour colour, float scale, float most) {
    const std::vector<Segment> segments = segments_of(canvas, seat, text);
    float width = 0;
    for (const Segment& segment : segments) {
        width += segment.width * scale;
    }
    const float squeeze = most > 0 && width > most ? most / width : 1;
    const float line = 24 * scale;
    // the line's words and pictures grow about its own place as one (Zoom::corners)
    const float kept_x = canvas.group_x, kept_y = canvas.group_y;
    canvas.group_x = kept_x >= 0 ? kept_x : x;
    canvas.group_y = kept_y >= 0 ? kept_y : y;
    float left = x + align_x(align, width * squeeze);
    const float top = y + align_y(align, line);
    for (const Segment& segment : segments) {
        if (segment.piece.kind == PieceKind::none) {
            for (const bool shadow : {true, false}) {
                Look look;
                look.x = left + (shadow ? 2 * scale : 0);
                look.y = top + (shadow ? 2 * scale : 0);
                look.scale_x = scale * squeeze;
                look.scale_y = scale;
                look.colour = shadow ? rgb(32, 32, 0, colour.a) : colour;
                draw_text(canvas, Font::text, segment.words, look);
            }
        } else {
            const float size = glyph_height / 24 * scale * squeeze;
            Look look;
            look.x = left + scale * squeeze;
            look.y = top + (line - 24 * size) / 2;
            look.colour = {1, 1, 1, colour.a};
            draw_piece_shadowed(canvas, segment.piece, 0, 0, size, look);
        }
        left += segment.width * scale * squeeze;
    }
    canvas.group_x = kept_x;
    canvas.group_y = kept_y;
}

void draw_footer(Canvas& canvas, std::string_view text) {
    static constexpr float scale = 0.7f, y = 462;
    const float width = prompt_words_width(canvas, canvas.seat, text, scale);
    const float kept_x = canvas.group_x, kept_y = canvas.group_y;
    canvas.group_x = 320; // the strip and its words as one
    canvas.group_y = y;
    draw_fill(canvas, 320 - width / 2 - 12, y - 13, width + 24, 26, {0, 0, 0, 0.45f});
    draw_prompt_words(canvas, canvas.seat, text, 320, y, Align::centre, {1, 1, 1, 0.95f}, scale, 600);
    canvas.group_x = kept_x;
    canvas.group_y = kept_y;
}

// ---------------------------------------------------------------- a capture's look at them all

void draw_glyph_sheet(Canvas& canvas) {
    draw_fill(canvas, -400, -100, 1440, 680, rgb(40, 70, 110));
    // every picture, at three sizes: the row's own, half, double
    struct Row {
        const char* name;
        GlyphCell first, last;
    };
    static constexpr Row rows[] = {
        {"GameCube", GlyphCell::gc_a, GlyphCell::gc_c_stick},       {"Xbox", GlyphCell::xb_a, GlyphCell::xb_menu},
        {"PlayStation", GlyphCell::ps_cross, GlyphCell::ps_touchpad}, {"Nintendo", GlyphCell::nt_a, GlyphCell::nt_minus},
        {"Steam Deck", GlyphCell::dk_a, GlyphCell::dk_menu},     {"Other pads", GlyphCell::gen_south, GlyphCell::gen_start},
        {"Every pad", GlyphCell::stick, GlyphCell::mouse},
    };
    float y = 14;
    for (const Row& row : rows) {
        draw_words(canvas, row.name, 8, y + 14, Align::left_centre, {1, 1, 1, 1}, 0.55f);
        float x = 110;
        for (int i = static_cast<int>(row.first); i <= static_cast<int>(row.last); ++i) {
            const GlyphCell cell = static_cast<GlyphCell>(i);
            const float width = glyph_width(cell) * 1.15f;
            draw_quad(canvas, bmp_glyphs, glyph_part(cell), x, y, width, 24 * 1.15f, {});
            x += width + 6;
        }
        y += 36;
    }
    // sizes, and keys
    float x = 8;
    for (const float size : {0.5f, 0.75f, 1.0f, 2.0f, 3.0f}) {
        draw_quad(canvas, bmp_glyphs, glyph_part(GlyphCell::gc_a), x, y + 8, 24 * size, 24 * size, {});
        draw_quad(canvas, bmp_glyphs, glyph_part(GlyphCell::ps_triangle), x + 24 * size + 2, y + 8, 24 * size,
                  24 * size, {});
        x += 50 * size + 10;
    }
    draw_prompt_words(canvas, 0, "Keys: {key:44} {key:8} {key:40} {key:225} {key:41} {move}", 8, y + 100,
                      Align::left_centre, {1, 1, 1, 1}, 0.8f);
}
