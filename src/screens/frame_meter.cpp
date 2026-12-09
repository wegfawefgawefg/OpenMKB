#include "screens/frame_meter.hpp"

#include "screens/text.hpp"
#include "screens/ui.hpp"

#include <algorithm>
#include <cstdio>

void draw_frame_meter(Canvas& canvas, const FramePace& pace) {
    // one line at the bottom right, a little in from the window's edges: the HUDs keep their numbers
    // above it and in the other corners
    static constexpr float scale = 0.5f;
    static constexpr float margin = 4, right = 640 - margin, bottom = 480 - margin, high = 13;
    char steps[16];
    if (pace.least_steps == pace.most_steps) {
        std::snprintf(steps, sizeof steps, "%d", pace.most_steps);
    } else {
        std::snprintf(steps, sizeof steps, "%d-%d", pace.least_steps, pace.most_steps);
    }
    // the work a frame costs, not the time between frames (that is only the display's refresh)
    char line[128];
    std::snprintf(line, sizeof line, "%.0f fps (gap worst %.1f ms)  work: CPU %.2f ms, GPU %.2f ms  %d ahead  %.0f steps/s, %s a frame",
                  static_cast<double>(pace.fps), static_cast<double>(pace.worst_ms), static_cast<double>(pace.cpu_ms),
                  static_cast<double>(pace.gpu_ms), pace.ahead, static_cast<double>(pace.steps_per_second), steps);
    const float width = text_width(Font::text, line) * scale;
    // all of it grows about the corner, and never wider than the window
    const Canvas kept = canvas;
    const float across = 640 + 2 * screen_spread(canvas) - 2 * margin;
    canvas.zoom = std::min(canvas.zoom, across / (width + 6));
    canvas.zoom_about = Zoom::corners;
    canvas.group_x = 640;
    canvas.group_y = 480;
    canvas.anchor = 1;
    draw_fill(canvas, right - width - 4, bottom - high, width + 6, high, {0, 0, 0, 0.55f});
    draw_words(canvas, line, right, bottom - high + 1, Align::right_top, {1, 1, 1, 1}, scale);
    canvas.zoom = kept.zoom;
    canvas.zoom_about = kept.zoom_about;
    canvas.group_x = kept.group_x;
    canvas.group_y = kept.group_y;
    canvas.anchor = kept.anchor;
}
