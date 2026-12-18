#pragma once
// The Vulkan renderer: takes models and pictures, draws Frames.
#include "formats/model.hpp"
#include "render/frame.hpp"

#include <string>

struct SDL_Window;
struct VulkanState; // the Vulkan objects (vk_internal.hpp)

// RenderOptions::render_scale for the GameCube's own pixels: both games drew into a 640x448 frame (NTSC
// 640x480 less 16 lines top and bottom, GXAdjustForOverscan(mode, 0, 16)). decomp: init.c init_tv;
// decomp2: avsystem.c auto_set_render_mode
inline constexpr int render_scale_gamecube = 0;

// the 3D's pixels for a picture this big: a percent of it, or the GameCube's 448 lines; 640 across from 4:3
// to 16:9 (game 2's wide mode stretched the same 640), wider or narrower than those keeping their pixel's shape
inline void scene_pixels(int box_width, int box_height, int render_scale, int& width, int& height) {
    if (render_scale == render_scale_gamecube) {
        const float aspect = static_cast<float>(box_width) / static_cast<float>(box_height > 0 ? box_height : 1);
        const float across = aspect < 4.0f / 3 ? 640 * aspect * 3 / 4 : aspect > 16.0f / 9 ? 640 * aspect * 9 / 16 : 640;
        width = static_cast<int>(across + 0.5f);
        height = 448;
        return;
    }
    const int scale = render_scale < 25 ? 25 : render_scale > 400 ? 400 : render_scale;
    width = box_width * scale / 100;
    height = box_height * scale / 100;
}

struct RenderOptions {
    bool vsync = true;
    int render_scale = 100; // percent of the window's pixels, or render_scale_gamecube
    int msaa = 2;
    int anisotropy = 16;
    bool box43 = false;  // the picture in the window's 4:3 middle, bars round it (picture_box)
};

struct Renderer {
    VulkanState* vk = nullptr;
    int width = 0; // the picture's pixels: the window's, or its 4:3 box's (RenderOptions::box43)
    int height = 0;
    RenderOptions options;
    std::string device; // the GPU and driver, for bug reports
};

bool renderer_init(Renderer& renderer, SDL_Window* window, std::string& error);
void renderer_shutdown(Renderer& renderer);
void renderer_set_options(Renderer& renderer, const RenderOptions& options);

// the set's models get ids first, first + 1, ... in order; -1 on failure
ModelId renderer_upload_models(Renderer& renderer, const ModelSet& set);
void renderer_free_models(Renderer& renderer, ModelId first);
// the picture of a model's first layer (or another of its first shape's), for a Surface
TextureId renderer_model_texture(const Renderer& renderer, ModelId model, int layer = 0);
TextureId renderer_upload_texture(Renderer& renderer, const Texture& texture);
void renderer_free_texture(Renderer& renderer, TextureId texture);

// waits until the frame before is on screen, so input read after this shows at the next refresh;
// call it once a frame, before reading input
void renderer_wait_display(Renderer& renderer);
// the time between the display's refreshes while v-sync holds frames to them; 0 when it doesn't
double renderer_refresh_seconds(const Renderer& renderer);
// v-sync the display doesn't hold frames to (Wayland's mailbox): the frame cap the game must keep, else 0
int renderer_paced_rate(const Renderer& renderer);
// the last frame: its time on the GPU, the time renderer_draw waited (not work), and how many frames
// it lets run ahead of the display
struct RendererTimes {
    double gpu_seconds = 0;
    double waited_seconds = 0;
    int ahead = 1;
};
RendererTimes renderer_times(const Renderer& renderer);
// the depth probes' answers of the last frame done (Scene::probes); read without waiting for the GPU
const ProbeAnswers& renderer_probes(const Renderer& renderer);
// draws and shows the frame; also writes it to `capture` (a .png) unless that is empty
bool renderer_draw(Renderer& renderer, const Frame& frame, const std::string& capture);
