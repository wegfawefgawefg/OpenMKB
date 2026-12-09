#pragma once
// The Vulkan renderer: takes models and pictures, draws Frames.
#include "formats/model.hpp"
#include "render/frame.hpp"

#include <string>

struct SDL_Window;
struct VulkanState; // the Vulkan objects (vk_internal.hpp)

struct RenderOptions {
    bool vsync = true;
    int render_scale = 100; // percent of the window's pixels
    int msaa = 2;
    int anisotropy = 16;
    bool chunky = false; // the 3D's pictures by their nearest texels, still from their mips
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
