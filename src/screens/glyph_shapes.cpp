#include "screens/glyph_shapes.hpp"

static constexpr Rgb gc_green = {0.08f, 0.66f, 0.55f}, gc_red = {0.9f, 0.12f, 0.16f},
                     gc_grey = {0.84f, 0.84f, 0.86f}, gc_purple = {0.5f, 0.36f, 0.9f},
                     gc_bar = {0.78f, 0.78f, 0.8f}, gc_yellow = {0.98f, 0.8f, 0.1f};
static constexpr Rgb xb_green = {0.36f, 0.72f, 0.2f}, xb_red = {0.86f, 0.18f, 0.16f},
                     xb_blue = {0.18f, 0.44f, 0.88f}, xb_yellow = {0.96f, 0.74f, 0.1f};
static constexpr Rgb dark = {0.2f, 0.2f, 0.23f}, darker = {0.13f, 0.13f, 0.15f}, deck = {0.24f, 0.26f, 0.3f};
static constexpr Rgb ps_blue = {0.49f, 0.7f, 0.94f}, ps_red = {1, 0.4f, 0.4f}, ps_pink = {0.88f, 0.6f, 0.8f},
                     ps_green = {0.25f, 0.9f, 0.65f};
static constexpr Rgb dark_halo = {0.05f, 0.05f, 0.06f};

static Recipe light_letters(float width, Body body, Rgb colour, const char* letters) {
    return {width, body, colour, Mark::letters, letters, black, white, 0.9f};
}
static Recipe dark_letters(float width, Body body, Rgb colour, const char* letters) {
    return {width, body, colour, Mark::letters, letters, white, dark_halo, 0.6f};
}
static Recipe dark_mark(float width, Body body, Rgb colour, Mark mark, Rgb ink = white) {
    return {width, body, colour, mark, "", ink, dark_halo, 0.5f};
}
static Recipe shoulder(Rgb colour, const char* letters, bool trigger) {
    Recipe recipe = dark_letters(32, Body::box, colour, letters);
    recipe.box_height = trigger ? 20 : 15;
    return recipe;
}

// in the order of GlyphCell
Recipe recipe_of(GlyphCell cell) {
    switch (cell) {
    case GlyphCell::gc_a: return light_letters(24, Body::sphere, gc_green, "A");
    case GlyphCell::gc_b: return light_letters(24, Body::sphere, gc_red, "B");
    case GlyphCell::gc_x: return {24, Body::kidney, gc_grey, Mark::letters, "X", black, white, 0.9f, 0};
    case GlyphCell::gc_y: return {24, Body::kidney, gc_grey, Mark::letters, "Y", black, white, 0.9f, 1};
    case GlyphCell::gc_z: {
        Recipe recipe = light_letters(26, Body::box, gc_purple, "Z");
        recipe.box_height = 17;
        return recipe;
    }
    case GlyphCell::gc_l: return light_letters(24, Body::bar, gc_bar, "L");
    case GlyphCell::gc_r: return light_letters(24, Body::bar, gc_bar, "R");
    case GlyphCell::gc_start: {
        Recipe recipe = light_letters(40, Body::box, gc_grey, "START");
        recipe.box_height = 15;
        return recipe;
    }
    case GlyphCell::gc_stick: return {24, Body::dome, gc_purple};
    case GlyphCell::gc_dpad: return {24, Body::dpad, gc_grey};
    case GlyphCell::gc_c_stick: return {24, Body::dome, gc_yellow, Mark::letters, "C", black, white, 0.9f, 1};
    case GlyphCell::xb_a: return light_letters(24, Body::sphere, xb_green, "A");
    case GlyphCell::xb_b: return light_letters(24, Body::sphere, xb_red, "B");
    case GlyphCell::xb_x: return light_letters(24, Body::sphere, xb_blue, "X");
    case GlyphCell::xb_y: return light_letters(24, Body::sphere, xb_yellow, "Y");
    case GlyphCell::xb_lb: return shoulder(dark, "LB", false);
    case GlyphCell::xb_rb: return shoulder(dark, "RB", false);
    case GlyphCell::xb_lt: return shoulder(dark, "LT", true);
    case GlyphCell::xb_rt: return shoulder(dark, "RT", true);
    case GlyphCell::xb_view: return dark_mark(24, Body::small_round, dark, Mark::two_squares);
    case GlyphCell::xb_menu: return dark_mark(24, Body::small_round, dark, Mark::lines);
    case GlyphCell::ps_cross: return dark_mark(24, Body::sphere, darker, Mark::cross, ps_blue);
    case GlyphCell::ps_circle: return dark_mark(24, Body::sphere, darker, Mark::ring, ps_red);
    case GlyphCell::ps_square: return dark_mark(24, Body::sphere, darker, Mark::square, ps_pink);
    case GlyphCell::ps_triangle: return dark_mark(24, Body::sphere, darker, Mark::triangle, ps_green);
    case GlyphCell::ps_l1: return shoulder(darker, "L1", false);
    case GlyphCell::ps_r1: return shoulder(darker, "R1", false);
    case GlyphCell::ps_l2: return shoulder(darker, "L2", true);
    case GlyphCell::ps_r2: return shoulder(darker, "R2", true);
    case GlyphCell::ps_share: return dark_mark(24, Body::small_round, darker, Mark::share);
    case GlyphCell::ps_create: return dark_mark(24, Body::small_round, darker, Mark::create);
    case GlyphCell::ps_options: return dark_mark(24, Body::small_round, darker, Mark::lines);
    case GlyphCell::ps_touchpad: return dark_mark(36, Body::box, darker, Mark::touchpad);
    case GlyphCell::nt_a: return dark_letters(24, Body::sphere, dark, "A");
    case GlyphCell::nt_b: return dark_letters(24, Body::sphere, dark, "B");
    case GlyphCell::nt_x: return dark_letters(24, Body::sphere, dark, "X");
    case GlyphCell::nt_y: return dark_letters(24, Body::sphere, dark, "Y");
    case GlyphCell::nt_l: return shoulder(dark, "L", false);
    case GlyphCell::nt_r: return shoulder(dark, "R", false);
    case GlyphCell::nt_zl: return shoulder(dark, "ZL", true);
    case GlyphCell::nt_zr: return shoulder(dark, "ZR", true);
    case GlyphCell::nt_plus: return dark_mark(24, Body::small_round, dark, Mark::plus);
    case GlyphCell::nt_minus: return dark_mark(24, Body::small_round, dark, Mark::minus);
    case GlyphCell::dk_a: return dark_letters(24, Body::sphere, deck, "A");
    case GlyphCell::dk_b: return dark_letters(24, Body::sphere, deck, "B");
    case GlyphCell::dk_x: return dark_letters(24, Body::sphere, deck, "X");
    case GlyphCell::dk_y: return dark_letters(24, Body::sphere, deck, "Y");
    case GlyphCell::dk_l1: return shoulder(deck, "L1", false);
    case GlyphCell::dk_r1: return shoulder(deck, "R1", false);
    case GlyphCell::dk_l2: return shoulder(deck, "L2", true);
    case GlyphCell::dk_r2: return shoulder(deck, "R2", true);
    case GlyphCell::dk_view: return dark_mark(24, Body::small_round, deck, Mark::two_squares);
    case GlyphCell::dk_menu: return dark_mark(24, Body::small_round, deck, Mark::lines);
    case GlyphCell::gen_south: return {24, Body::diamond, gc_grey, Mark::none, "", black, white, 0, 0};
    case GlyphCell::gen_east: return {24, Body::diamond, gc_grey, Mark::none, "", black, white, 0, 1};
    case GlyphCell::gen_west: return {24, Body::diamond, gc_grey, Mark::none, "", black, white, 0, 2};
    case GlyphCell::gen_north: return {24, Body::diamond, gc_grey, Mark::none, "", black, white, 0, 3};
    case GlyphCell::gen_l1: return shoulder(dark, "L1", false);
    case GlyphCell::gen_r1: return shoulder(dark, "R1", false);
    case GlyphCell::gen_l2: return shoulder(dark, "L2", true);
    case GlyphCell::gen_r2: return shoulder(dark, "R2", true);
    case GlyphCell::gen_back: return dark_mark(24, Body::small_round, dark, Mark::two_squares);
    case GlyphCell::gen_start: return dark_mark(24, Body::small_round, dark, Mark::lines);
    case GlyphCell::stick: return {24, Body::dome, dark};
    case GlyphCell::stick_left_press: return {24, Body::dome, dark, Mark::letters, "L", black, white, 0.9f};
    case GlyphCell::stick_right_press: return {24, Body::dome, dark, Mark::letters, "R", black, white, 0.9f};
    case GlyphCell::dpad: return {24, Body::dpad, {0.42f, 0.42f, 0.46f}};
    case GlyphCell::home: return dark_letters(24, Body::small_round, dark, "H");
    case GlyphCell::other: return dark_letters(24, Body::small_round, dark, "?");
    case GlyphCell::keycap: return {24, Body::keycap, {0.93f, 0.93f, 0.9f}};
    case GlyphCell::mouse: return {24, Body::mouse, {0.93f, 0.93f, 0.9f}, Mark::mouse_buttons, "", {0.3f, 0.3f, 0.32f}};
    case GlyphCell::count: break;
    }
    return {24, Body::sphere, gc_grey};
}

// ---------------------------------------------------------------- shapes

static float smooth(float a, float b, float v) {
    const float t = clamp01((v - a) / (b - a));
    return t * t * (3 - 2 * t);
}

static float round_box(float x, float y, float half_w, float half_h, float radius) {
    const float qx = std::abs(x) - half_w + radius, qy = std::abs(y) - half_h + radius;
    return length(std::max(qx, 0.0f), std::max(qy, 0.0f)) + std::min(std::max(qx, qy), 0.0f) - radius;
}
static float ellipse(float x, float y, float rx, float ry) {
    return (length(x / rx, y / ry) - 1) * std::min(rx, ry);
}
static float segment(float x, float y, float ax, float ay, float bx, float by) {
    const float px = x - ax, py = y - ay, dx = bx - ax, dy = by - ay;
    const float t = clamp01((px * dx + py * dy) / (dx * dx + dy * dy));
    return length(px - dx * t, py - dy * t);
}
// an equilateral triangle pointing up, `r` from its middle to an edge's middle... about
static float triangle(float x, float y, float r) {
    const float k = std::sqrt(3.0f);
    x = std::abs(x) - r;
    y = -y + r / k;
    if (x + k * y > 0) {
        const float nx = (x - k * y) / 2, ny = (-k * x - y) / 2;
        x = nx;
        y = ny;
    }
    x -= std::clamp(x, -2 * r, 0.0f);
    return -length(x, y) * (y < 0 ? -1.0f : 1.0f);
}
static float kidney_angle(int which) {
    return which == 0 ? -0.6f : 0.6f;
}

// the body's edge: negative inside
// Body::diamond's four buttons: where, and the lit one bigger
static constexpr float diamond_at[4][2] = {{0, 6.8f}, {6.8f, 0}, {-6.8f, 0}, {0, -6.8f}};
static float diamond_radius(const Recipe& recipe, int button) {
    return button == recipe.which ? 5.3f : 3.3f;
}

float body_distance(const Recipe& recipe, float x, float y) {
    const float cx = recipe.width / 2, cy = 12;
    x -= cx;
    y -= cy;
    switch (recipe.body) {
    case Body::sphere:
        return length(x, y) - 10.5f;
    case Body::small_round:
        return length(x, y) - 8.5f;
    case Body::kidney: {
        const float a = kidney_angle(recipe.which), c = std::cos(a), s = std::sin(a);
        return ellipse(x * c - y * s, x * s + y * c, 11, 7.5f);
    }
    case Body::bar:
        return round_box(x, y, 11, 9.5f, 1.2f);
    case Body::box:
        return round_box(x, y, cx - 1.2f, recipe.box_height / 2, recipe.box_height > 18 ? 7 : 4);
    case Body::dome:
        return std::min(ellipse(x, y - 4.5f, 10.5f, 6.5f), length(x, y + 1) - 8.5f);
    case Body::dpad:
        return std::min(round_box(x, y, 4.2f, 10.5f, 1.2f), round_box(x, y, 10.5f, 4.2f, 1.2f));
    case Body::diamond: {
        float d = 100;
        for (int i = 0; i < 4; ++i) {
            d = std::min(d, length(x - diamond_at[i][0], y - diamond_at[i][1]) - diamond_radius(recipe, i));
        }
        return d;
    }
    case Body::keycap:
        return round_box(x, y, 11, 11, 4);
    case Body::mouse:
        return round_box(x, y, 7.5f, 10.5f, 7);
    }
    return 1;
}

// a glossy ball's light: n is the point on it, -1 to 1 across
static Rgb ball_light(Rgb base, float nx, float ny) {
    const float top = clamp01(0.5f - 0.6f * ny - 0.15f * nx);
    Rgb colour = mix(times(base, 0.55f), {std::min(base.r * 1.2f + 0.08f, 1.0f), std::min(base.g * 1.2f + 0.08f, 1.0f),
                                          std::min(base.b * 1.2f + 0.08f, 1.0f)},
                     std::pow(top, 0.8f));
    const float edge = length(nx, ny);
    colour = times(colour, 1 - 0.22f * smooth(0.7f, 1, edge));
    // the light the floor throws back, low on the rim
    colour = mix(colour, times(base, 1.2f), 0.35f * smooth(0.65f, 1, edge) * clamp01(ny));
    // the shine
    const float shine = 1 - length((nx + 0.32f) / 0.42f, (ny + 0.52f) / 0.24f);
    return mix(colour, white, 0.65f * clamp01(shine * 3));
}

static Rgb flat_light(Rgb base, float y, float top, float bottom) {
    const float t = clamp01((y - top) / std::max(bottom - top, 0.01f));
    Rgb colour = mix(times(base, 1.3f), times(base, 0.7f), t);
    return mix(colour, white, 0.22f * (1 - smooth(0.15f, 0.4f, t)));
}

Rgb body_colour(const Recipe& recipe, float x, float y) {
    const float cx = recipe.width / 2, cy = 12;
    const float dx = x - cx, dy = y - cy;
    switch (recipe.body) {
    case Body::sphere:
        return ball_light(recipe.colour, dx / 10.5f, dy / 10.5f);
    case Body::small_round:
        return ball_light(recipe.colour, dx / 8.5f, dy / 8.5f);
    case Body::kidney: {
        const float a = kidney_angle(recipe.which), c = std::cos(a), s = std::sin(a);
        const float u = (dx * c - dy * s) / 11, v = (dx * s + dy * c) / 7.5f;
        return ball_light(recipe.colour, u * c + v * s * 0.7f, -u * s + v * c);
    }
    case Body::bar:
        return flat_light(recipe.colour, y, cy - 9.5f, cy + 9.5f);
    case Body::box:
    case Body::keycap: {
        const float half = recipe.body == Body::keycap ? 11 : recipe.box_height / 2;
        return flat_light(recipe.colour, y, cy - half, cy + half);
    }
    case Body::dome: {
        const Rgb cap = recipe.which == 1 ? recipe.colour : Rgb{0.86f, 0.86f, 0.88f};
        if (length(dx, dy + 1) < 8.5f) {
            // ridged grey, as the disc's stick
            const float r = length(dx + 1, dy + 3);
            const float ridge = 0.5f + 0.5f * std::cos(r * 6.2832f / 2.4f);
            return times(ball_light(cap, dx / 8.5f, (dy + 1) / 8.5f), 1 - 0.14f * ridge);
        }
        return ball_light(recipe.which == 1 ? times(recipe.colour, 0.75f) : recipe.colour, dx / 10.5f,
                          (dy - 4.5f) / 6.5f);
    }
    case Body::mouse:
        return ball_light(recipe.colour, dx / 7.5f, dy / 10.5f);
    case Body::dpad:
        return flat_light(recipe.colour, y, cy - 10.5f, cy + 10.5f);
    case Body::diamond: {
        // the lit one in the colour that place has on most pads: south green, east red, west blue, north yellow
        static constexpr Rgb lit[4] = {{0.3f, 0.78f, 0.25f}, {0.9f, 0.22f, 0.2f}, {0.25f, 0.5f, 0.95f},
                                       {0.98f, 0.8f, 0.15f}};
        for (int i = 0; i < 4; ++i) {
            const float px = dx - diamond_at[i][0], py = dy - diamond_at[i][1];
            const float radius = diamond_radius(recipe, i);
            if (length(px, py) < radius + 0.3f) {
                return ball_light(i == recipe.which ? lit[i & 3] : Rgb{0.3f, 0.3f, 0.34f}, px / radius, py / radius);
            }
        }
        return recipe.colour;
    }
    }
    return recipe.colour;
}

// the mark's edge for the drawn shapes: negative inside
float mark_distance(const Recipe& recipe, float x, float y) {
    x -= recipe.width / 2;
    y -= 12;
    switch (recipe.mark) {
    case Mark::cross:
        return std::min(segment(x, y, -4.6f, -4.6f, 4.6f, 4.6f), segment(x, y, -4.6f, 4.6f, 4.6f, -4.6f)) - 1.05f;
    case Mark::ring:
        return std::abs(length(x, y) - 4.9f) - 1.05f;
    case Mark::square:
        return std::abs(round_box(x, y, 4.4f, 4.4f, 0.3f)) - 1.0f;
    case Mark::triangle:
        return std::abs(triangle(x, y + 0.9f, 5.6f)) - 1.0f;
    case Mark::lines:
        return std::min({segment(x, y, -3.6f, -2.8f, 3.6f, -2.8f), segment(x, y, -3.6f, 0, 3.6f, 0),
                         segment(x, y, -3.6f, 2.8f, 3.6f, 2.8f)}) - 0.75f;
    case Mark::two_squares:
        return std::min(std::abs(round_box(x + 1.3f, y + 1.3f, 2.6f, 2.3f, 0.3f)) - 0.6f,
                        round_box(x - 1.5f, y - 1.3f, 2.9f, 2.5f, 0.3f));
    case Mark::share:
        return std::min({segment(x, y, 0, -4.2f, 0, 2.2f), segment(x, y, 0, -4.4f, -2.6f, -1.8f),
                         segment(x, y, 0, -4.4f, 2.6f, -1.8f), segment(x, y, -3.8f, 1.2f, -3.8f, 4.2f),
                         segment(x, y, 3.8f, 1.2f, 3.8f, 4.2f), segment(x, y, -3.8f, 4.2f, 3.8f, 4.2f)}) - 0.7f;
    case Mark::create:
        return std::min({segment(x, y, -2.8f, -3.8f, -2.8f, 3.8f), segment(x, y, 0, -4.4f, 0, 4.4f),
                         segment(x, y, 2.8f, -3.8f, 2.8f, 3.8f)}) - 0.75f;
    case Mark::touchpad:
        return std::abs(round_box(x, y, 12, 5, 1.5f)) - 0.7f;
    case Mark::plus:
        return std::min(segment(x, y, -4, 0, 4, 0), segment(x, y, 0, -4, 0, 4)) - 1.1f;
    case Mark::minus:
        return segment(x, y, -4, 0, 4, 0) - 1.1f;
    case Mark::mouse_buttons: // the seam between the two buttons, and under them
        return std::min(segment(x, y, 0, -10.5f, 0, -2), segment(x, y, -7.5f, -2, 7.5f, -2)) - 0.55f;
    case Mark::none:
    case Mark::letters:
        break;
    }
    return 100;
}
