#pragma once
// The renderer's Vulkan objects, shared by src/render/vk_*.cpp only.
#include "render/renderer.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <span>
#include <vector>
#include <vulkan/vulkan.h>

// a piece of one of the big blocks of GPU memory (vk_memory.cpp)
struct GpuMemory {
    int block = -1; // in VulkanState::blocks
    VkDeviceSize offset = 0, size = 0;
};

struct MemoryRange {
    VkDeviceSize offset = 0, size = 0;
};

// one vkAllocateMemory that many buffers or many images are placed in
struct MemoryBlock {
    VkDeviceMemory memory = VK_NULL_HANDLE; // null when given back
    std::uint32_t type = 0;
    bool images = false; // images and buffers kept apart, so their granularity never matters
    bool alone = false;  // made for one big thing, given back with it
    VkDeviceSize size = 0, used = 0;
    void* mapped = nullptr; // host-visible blocks stay mapped
    std::vector<MemoryRange> free; // by offset, none touching
};

struct GpuBuffer {
    VkBuffer buffer = VK_NULL_HANDLE;
    GpuMemory memory;
    VkDeviceSize size = 0;
    void* mapped = nullptr; // host-visible buffers stay mapped
};

struct GpuImage {
    VkImage image = VK_NULL_HANDLE;
    GpuMemory memory;
    VkImageView view = VK_NULL_HANDLE;
    int width = 0, height = 0;
};

struct GpuModel {
    int set = -1; // in VulkanState::sets; -1 when freed
    std::int32_t first_vertex = 0;
    Vec3 centre = {0, 0, 0};
    float radius = 0;
    // first_index counts in the set's indices, and the layers' textures are TextureIds
    std::vector<ModelShape> shapes;
};

// a file of models: their vertices and indices one after the other, and its pictures
struct GpuModelSet {
    ModelId first = -1; // -1 when freed
    int count = 0;
    GpuBuffer vertices;
    GpuBuffer indices;
    std::vector<TextureId> textures;
};

// what a model pipeline is made for
struct PipelineKey {
    Factor src = Factor::src_alpha;
    Factor dst = Factor::inv_src_alpha;
    Cull cull = Cull::back;
    bool depth_test = true;
    bool depth_write = true;
    bool depth_behind = false; // GX_GEQUAL
    bool depth_always = false; // GX_ALWAYS, written
};

struct SamplerKey {
    Wrap u = Wrap::repeat;
    Wrap v = Wrap::repeat;
    bool nearest = false;
    bool mips = true;
    float lod_bias = 0;
};

// the GPU's copies, as model.vert and model.frag lay them out
struct GpuLight {
    float place[4]; // in camera space: the way to a directional light (w 0), or a point light (1)
    float colour[4];
    float falloff[4];
    float spot[4];
    float spot_direction[4]; // in camera space
};

struct GpuSurface {
    float place[2][4], bend_place[2][4]; // rows, from camera space
    float light[4];                      // in camera space; w the bend
    float bend_rows[2][4];               // Surface::bend_rows
    float layers[3][4];                  // Surface::layers
};

struct GpuShadow {
    float place[4]; // in camera space; w the radius
    float way[4];   // w the reach
    float colour[4]; // w: the made picture's slot, or -1 for a ball's round one
    float rows[3][4]; // a picture's: camera space to u, v and the falloff
};

struct GpuScene {
    float projection[16]; // by columns
    float ambient[4];
    float fog_colour[4];
    float fog[4]; // kind (0 none), start, end
    int light_count[4]; // lights, shadows
    float screen[4]; // pixels across and down
    float plane[4];  // in camera space: nothing under it is drawn
    GpuLight lights[max_lights];
    GpuSurface surfaces[max_surfaces];
    GpuShadow shadows[max_shadows];
};

struct GpuDraw {
    float to_camera[3][4]; // rows
    float colour[4];
    float add[4];
    // the specular layers' ways to look at a normal (avdisp.c, u_compute_post_transform_tex_mtx)
    float view_right[4], view_up[4];
    float world_right[4], world_up[4], world_look[4];
    float world_colour[4];
    float uv_scroll[2];
    std::int32_t scene;
    std::int32_t first_bone; // -1 for none
    std::uint32_t light_mask;
    std::int32_t surface; // in the scene's, -1 for none
    std::uint32_t shadows; // how many of the scene's fall on it
    float uv_scale_v;
    float ambient[4]; // w 1: in place of the scene's
};

struct GpuBone {
    float rows[3][4];
};

// a shape's push constants
struct ShapeConstants {
    std::uint32_t draw;
    std::uint32_t flags;             // shape_* below
    std::uint32_t material, ambient; // R G B A bytes
    std::uint32_t layer_count;
    std::uint32_t layers[3]; // LayerKind, LayerColour, LayerAlpha, channel, scrolls: 4 bits apiece
    std::uint32_t tints[3];  // R G B A bytes
    std::uint32_t surface;   // SurfaceKind + 1, 0 for none
};
// Vulkan: a set is a shape's three pictures and its surface's three
inline constexpr int pictures_in_set = 6;
inline constexpr std::uint32_t shape_lit = 1, shape_vertex_colours = 2, shape_fog = 4;

struct SpriteVertex {
    float position[2]; // in the window, -1..1
    float uv[2];
    float colour[4];
    float add[4];
};

// a Quad's corner: where it is on the screen before the divide, as the scene's projection puts it
struct QuadVertex {
    float position[4];
    float uv[2];
    float colour[4];
    float bend_uv[4]; // and 1 where the mask's red is its alpha
    float bend_row0[4]; // and its fog's depth, or -1
    float bend_row1[4]; // and its scene
};

struct VulkanState {
    SDL_Window* window = nullptr;
    RenderOptions options; // what the targets and samplers were made for

    // device
    VkInstance instance = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    std::uint32_t family = 0;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    float max_anisotropy = 0; // 0 when the device can't
    float max_lod_bias = 0;
    VkSampleCountFlags sample_counts = VK_SAMPLE_COUNT_1_BIT; // that the device can do
    VkPhysicalDeviceMemoryProperties memory_properties{};
    std::vector<MemoryBlock> blocks;

    // one frame in flight
    VkCommandPool pool = VK_NULL_HANDLE;
    VkCommandBuffer command = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;
    VkSemaphore acquired = VK_NULL_HANDLE;
    // one a swapchain image: a semaphore given to a present can be signalled again only once its
    // image comes back from the acquire
    std::vector<VkSemaphore> finished;

    // the window's swapchain
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    VkExtent2D swap_extent{};
    VkRect2D picture{}; // the part of the window drawn in: all of it, or the 4:3 box (RenderOptions::box43)
    VkPresentModeKHR present_mode = VK_PRESENT_MODE_FIFO_KHR;
    std::vector<VkImage> swap_images;
    bool swap_stale = true;

    // the targets: the scenes' (at the render scale, many samples a pixel), resolved to `scene`;
    // that is scaled into `output` (the window's size), which takes the sprites
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
    GpuImage scene_samples, depth, scene, output;
    // the reflections, at half the size and one sample a pixel: they are only ever read as pictures
    GpuImage mirror_depth, mirror;
    // the scenes as drawn before what shows screen_copy, at half the size
    GpuImage copy;
    // and before the quads that show screen_whole, whole, with the depth (as many samples as `depth`)
    GpuImage whole, depth_copy;
    bool whole_kept = false; // `whole` holds a copy made at its size, kept for Scene::keep_whole
    // the scenes' own pictures (Scene::pictures), a slot each in the frame, kept at the last size asked;
    // drawn as the reflections are, with the depth they share
    GpuImage made_depth;
    std::array<GpuImage, max_made_pictures> made;
    std::array<VkFramebuffer, max_made_pictures> made_framebuffers{};
    VkRenderPass scene_pass = VK_NULL_HANDLE;
    VkRenderPass mirror_pass = VK_NULL_HANDLE; // one sample, left for the shaders to read
    bool one_sample = false; // the pass being recorded is the mirrors' (the pipelines to use)
    VkRenderPass sprite_pass = VK_NULL_HANDLE;
    // the scenes' pass in two, around the screen copy: the first keeps its samples and depth, the
    // second goes on from them
    VkRenderPass scene_split_pass = VK_NULL_HANDLE;
    VkRenderPass scene_resume_pass = VK_NULL_HANDLE;
    VkFramebuffer scene_framebuffer = VK_NULL_HANDLE;
    VkFramebuffer mirror_framebuffer = VK_NULL_HANDLE;
    VkFramebuffer sprite_framebuffer = VK_NULL_HANDLE;

    // shading. Set 0: the frame's scenes, draws and bones. Set 1: a shape's three pictures
    VkDescriptorSetLayout frame_layout = VK_NULL_HANDLE;
    VkDescriptorSetLayout texture_layout = VK_NULL_HANDLE;
    VkPipelineLayout pipeline_layout = VK_NULL_HANDLE;
    VkDescriptorPool frame_pool = VK_NULL_HANDLE;
    VkDescriptorPool texture_pool = VK_NULL_HANDLE;
    VkDescriptorSet frame_set = VK_NULL_HANDLE;
    VkDescriptorSet mirror_set = VK_NULL_HANDLE; // the same, for drawing the reflections
    VkShaderModule model_vert = VK_NULL_HANDLE, model_frag = VK_NULL_HANDLE;
    VkShaderModule sprite_vert = VK_NULL_HANDLE, sprite_frag = VK_NULL_HANDLE;
    VkShaderModule quad_vert = VK_NULL_HANDLE, quad_frag = VK_NULL_HANDLE;
    VkShaderModule quad_frag_samples = VK_NULL_HANDLE; // reads depth_copy's many samples
    std::map<std::uint32_t, VkPipeline> pipelines; // the models', by their key's bits
    VkPipeline sprite_pipelines[2] = {};           // by SpriteBlend
    VkPipeline quad_pipelines[8] = {};             // by SpriteBlend, 2 if it tests depth, 4 if one sample
    VkPipeline mask_pipelines[2] = {};             // Scene::depth_masks', 1 if one sample
    std::map<std::uint32_t, VkSampler> samplers;
    std::map<std::array<std::uint32_t, pictures_in_set * 2>, VkDescriptorSet> texture_sets;
    VkDescriptorSet scene_picture_set = VK_NULL_HANDLE; // scene_picture's, and the view it was written with
    VkImageView scene_picture_view = VK_NULL_HANDLE;

    // the frame's data
    GpuBuffer scenes, draws, bones, sprites, quads;
    std::vector<QuadVertex> quad_vertices; // kept from frame to frame, not to be made again
    std::vector<std::uint32_t> scene_quads; // each scene's first vertex in `quads`, as in scene_shapes
    std::vector<std::uint32_t> scene_copied; // each scene's first shape that shows screen_copy
    // depth probes: an occlusion query each, a quad each in `quads`; the frame's keys by query, and
    // the answers read once the frame is done
    VkQueryPool probes = VK_NULL_HANDLE;
    std::vector<std::uint32_t> scene_probes; // each scene's first query, and one past its last after
    std::uint32_t probe_vertices[max_probes] = {}; // each query's first vertex in `quads`
    int probe_count = 0, probes_in_flight = 0;
    std::uint32_t probe_keys[max_probes] = {}, probe_keys_in_flight[max_probes] = {};
    ProbeAnswers probe_answers;

    // what has been uploaded
    std::vector<GpuModel> models;
    std::vector<GpuModelSet> sets;
    std::vector<GpuImage> textures;
    TextureId white = no_texture;
    // freed since the last submit (the frame in flight or the pending uploads may still read them),
    // and freed before it, destroyed once its frame is done
    std::vector<GpuBuffer> freed_buffers, freed_buffers_submitted;
    std::vector<GpuImage> freed_images, freed_images_submitted;
    std::vector<TextureId> freed_textures; // their sets go before the next frame looks any up

    // uploads are recorded into a command buffer of their own, submitted with the next frame (two,
    // one recorded while the other's frame is in flight); their bytes come from a ring
    VkCommandBuffer upload_commands[2] = {};
    int upload_index = 0;
    VkCommandBuffer uploads = VK_NULL_HANDLE; // the one being recorded, null when none is
    GpuBuffer staging;
    VkDeviceSize staging_head = 0, staging_pending = 0, staging_in_flight = 0;
    std::vector<GpuBuffer> staging_extra, staging_extra_in_flight; // what the ring had no room for

    // waiting for the display (vk_pacing.cpp): VK_KHR_present_wait's wait (null without), the last
    // present's id and the last one seen on screen, when this frame began, and until when frames
    // run two ahead
    PFN_vkWaitForPresentKHR wait_for_present = nullptr;
    std::uint64_t present_id = 0, shown_id = 0;
    std::uint64_t frame_begin = 0;
    double refresh_ns = 1e9 / 60;
    std::uint64_t two_ahead_until = 0;
    // the last frame's time on the GPU
    VkQueryPool timestamps = VK_NULL_HANDLE;
    double timestamp_period = 1; // ns a tick
    std::uint64_t timestamp_mask = 0;
    bool timestamps_written = false;
    double gpu_ns = 0;
    // this frame's waits on the CPU in renderer_draw (the last frame's fence, the image, the present)
    double waited_ns = 0;
    bool paced = false; // v-sync asked for but not FIFO (Wayland): the game keeps to the refresh
};

// vk_device.cpp
bool vk_check(VkResult result, const char* what); // false and SDL's error set on a failure
bool vk_create_buffer(VulkanState& vk, VkDeviceSize size, VkBufferUsageFlags usage,
                      VkMemoryPropertyFlags flags, GpuBuffer& out);
bool vk_create_mapped_buffer(VulkanState& vk, VkDeviceSize size, VkBufferUsageFlags usage,
                             GpuBuffer& out);
void vk_destroy_buffer(VulkanState& vk, GpuBuffer& buffer);
bool vk_create_image(VulkanState& vk, int width, int height, int levels,
                     VkSampleCountFlagBits samples, VkFormat format, VkImageUsageFlags usage,
                     GpuImage& out);
void vk_destroy_image(VulkanState& vk, GpuImage& image);
void vk_barrier(VkCommandBuffer command, VkImage image, VkImageLayout from, VkImageLayout to,
                int levels = 1);
// a one-off command buffer, run and waited for (captures only)
VkCommandBuffer vk_begin_once(VulkanState& vk);
bool vk_end_once(VulkanState& vk, VkCommandBuffer command);

// vk_memory.cpp: blocks of memory, and the staging ring
void vk_free_memory(VulkanState& vk); // every block, at the end
// the command buffer uploads are recorded into, begun if it isn't
VkCommandBuffer vk_upload_commands(VulkanState& vk);
// bytes into staging for a copy recorded in vk_upload_commands
bool vk_stage(VulkanState& vk, const void* data, VkDeviceSize size, VkBuffer& buffer, VkDeviceSize& offset);
// the uploads ended, for the frame's submit (null when there are none), their staging the frame's
VkCommandBuffer vk_end_uploads(VulkanState& vk);
void vk_uploads_done(VulkanState& vk); // the frame they went with is done

// vk_resources.cpp: once the last frame is done, what was freed before it is destroyed, and freed
// textures' sets dropped; after a submit, what was freed since is the next frame's to destroy
void vk_release_freed(VulkanState& vk);
void vk_freed_submitted(VulkanState& vk);

// vk_target.cpp: the swapchain and targets made again when the window or the options changed
bool vk_fit_window(VulkanState& vk);
// a made picture's slot at this size, made again if it was another; false when it can't be
bool vk_fit_made(VulkanState& vk, int slot, int width, int height);
void vk_destroy_targets(VulkanState& vk);
bool vk_save_capture(VulkanState& vk, const std::string& path);

// vk_pipeline.cpp
bool vk_create_shading(VulkanState& vk);
void vk_destroy_shading(VulkanState& vk);
void vk_destroy_pipelines(VulkanState& vk);
VkPipeline vk_model_pipeline(VulkanState& vk, const PipelineKey& key);
// the model pipelines with these keys' bits made again (for new passes), not in the frames that show them
void vk_remake_pipelines(VulkanState& vk, std::span<const std::uint32_t> used);
PipelineKey vk_shape_key(const ModelShape& shape, const ModelDraw& draw, bool mirrored = false);
VkPipeline vk_sprite_pipeline(VulkanState& vk, SpriteBlend blend);
VkPipeline vk_quad_pipeline(VulkanState& vk, SpriteBlend blend, bool depth_test);
// the quads' shaders writing depth alone, whatever is there
VkPipeline vk_mask_pipeline(VulkanState& vk);
VkDescriptorSet vk_texture_set(VulkanState& vk, const TextureId (&textures)[pictures_in_set],
                               const SamplerKey (&samplers)[pictures_in_set]);
void vk_forget_textures(VulkanState& vk); // every texture set and sampler made again
// the sets that name these textures (made_slot ones too) given back; no frame may be using them
void vk_forget_sets(VulkanState& vk, std::span<const TextureId> textures);
void vk_write_frame_set(VulkanState& vk);

// vk_scenes.cpp: the frame's data for the GPU and its shapes in the order they are drawn, a list a
// scene; then the draws themselves (inside the scenes' pass)
struct ShapeDraw {
    std::uint32_t index; // in the frame's GpuDraws
    const ModelDraw* draw;
    const GpuModel* model;
    const ModelShape* shape;
    const Scene* scene;
    int made_base; // the slot of the scene's made_picture(0)
};
// a quad's fourth picture: the depth as screen_whole's copy was made
inline constexpr TextureId screen_depth = -5;
// a made picture's texture in the frame: its slot's
constexpr TextureId made_slot(int slot) {
    return -1024 - slot;
}
// the scenes in the order they are drawn: every scene's pictures, Frame::reflections, Frame::scenes
struct SceneList {
    std::vector<const Scene*> scenes;
    std::vector<int> made_base; // each one's first slot
    std::size_t pictures = 0, reflections = 0;
    bool copies = false; // some scene's shapes show screen_copy, or its quads screen_whole
    bool whole = false;  // some scene's quads show screen_whole
    bool keep_whole = false; // and the copy an earlier frame made is kept
};
// the shapes of all of them, in that order
bool vk_prepare_scenes(VulkanState& vk, const Frame& frame, SceneList& list,
                       std::vector<std::vector<ShapeDraw>>& scene_shapes);
// `first` is the first of the scenes in the list
// `part`: 0 all of each, 1 what is drawn before the screen copy, 2 what shows it
void vk_record_scenes(VulkanState& vk, std::span<const Scene* const> scenes, const GpuImage& target,
                      std::span<const std::vector<ShapeDraw>> scene_shapes, std::size_t first, int part = 0);

// vk_sprites.cpp: the same for the sprites
bool vk_prepare_sprites(VulkanState& vk, const Frame& frame);
void vk_record_sprites(VulkanState& vk, const Frame& frame);

// vk_frame.cpp: bytes into one of the frame's mapped buffers, made bigger when they don't fit (no
// frame is in flight)
bool vk_fill_buffer(VulkanState& vk, const void* data, VkDeviceSize size, VkBufferUsageFlags usage,
                    GpuBuffer& buffer);

// vk_pacing.cpp: the present-wait extensions added when the device has them (returns the features
// to chain), and the present's part
struct PresentWaitFeatures {
    VkPhysicalDevicePresentIdFeaturesKHR id{};
    VkPhysicalDevicePresentWaitFeaturesKHR wait{};
};
const void* vk_present_wait_offer(VulkanState& vk, PresentWaitFeatures& features,
                                  std::vector<const char*>& extensions);
void vk_pacing_swapchain(VulkanState& vk); // a new swapchain
VkResult vk_pacing_present(VulkanState& vk, VkPresentInfoKHR& present);
