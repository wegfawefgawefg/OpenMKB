// The swapchain, and the pictures the frame is drawn into.
#include "render/sprite_frame.hpp"
#include "render/vk_internal.hpp"

#include <SDL3/SDL.h>
#include <algorithm>

// plain 8-bit colour, as the GameCube's, and float depth: 1 near, 0 far
static constexpr VkFormat colour_format = VK_FORMAT_R8G8B8A8_UNORM;
static constexpr VkFormat depth_format = VK_FORMAT_D32_SFLOAT;

// v-sync on is FIFO (always there), except on Wayland: there FIFO blocks the whole loop while the
// window is hidden and can't report a frame on screen, so it is mailbox (no tearing) with the game
// keeping to the refresh itself (vk.paced). Off is mailbox where the surface has it (no tearing, no
// wait), else immediate
static VkPresentModeKHR pick_present_mode(VulkanState& vk) {
    std::uint32_t count = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(vk.physical, vk.surface, &count, nullptr);
    std::vector<VkPresentModeKHR> modes(count);
    vkGetPhysicalDeviceSurfacePresentModesKHR(vk.physical, vk.surface, &count, modes.data());
    const bool has_mailbox = std::find(modes.begin(), modes.end(), VK_PRESENT_MODE_MAILBOX_KHR) != modes.end();
    const char* driver = SDL_GetCurrentVideoDriver();
    const bool wayland = driver && SDL_strcmp(driver, "wayland") == 0;
    vk.paced = vk.options.vsync && wayland && has_mailbox;
    if (vk.options.vsync) {
        return vk.paced ? VK_PRESENT_MODE_MAILBOX_KHR : VK_PRESENT_MODE_FIFO_KHR;
    }
    for (VkPresentModeKHR wanted : {VK_PRESENT_MODE_MAILBOX_KHR, VK_PRESENT_MODE_IMMEDIATE_KHR}) {
        if (std::find(modes.begin(), modes.end(), wanted) != modes.end()) {
            return wanted;
        }
    }
    return VK_PRESENT_MODE_FIFO_KHR;
}

static bool make_swapchain(VulkanState& vk, const VkSurfaceCapabilitiesKHR& capabilities,
                           VkExtent2D extent) {
    std::uint32_t count = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(vk.physical, vk.surface, &count, nullptr);
    std::vector<VkSurfaceFormatKHR> formats(count);
    vkGetPhysicalDeviceSurfaceFormatsKHR(vk.physical, vk.surface, &count, formats.data());
    if (formats.empty()) {
        return SDL_SetError("no Vulkan surface formats");
    }
    VkSurfaceFormatKHR format = formats.front();
    for (const VkSurfaceFormatKHR& f : formats) {
        if (f.format == VK_FORMAT_B8G8R8A8_UNORM || f.format == VK_FORMAT_R8G8B8A8_UNORM) {
            format = f;
            break;
        }
    }
    vk.present_mode = pick_present_mode(vk);
    VkSwapchainCreateInfoKHR info{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    info.surface = vk.surface;
    info.presentMode = vk.present_mode;
    // v-sync queues as many frames as there are images: the fewest it takes, or one spare where
    // frames wait for the display (vk_pacing.cpp)
    info.minImageCount = capabilities.minImageCount + 1;
    if (vk.present_mode == VK_PRESENT_MODE_FIFO_KHR && !vk.wait_for_present) {
        info.minImageCount = std::max(capabilities.minImageCount, 2u);
    }
    if (capabilities.maxImageCount) {
        info.minImageCount = std::min(info.minImageCount, capabilities.maxImageCount);
    }
    info.imageFormat = format.format;
    info.imageColorSpace = format.colorSpace;
    info.imageExtent = extent;
    info.imageArrayLayers = 1;
    info.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.preTransform = capabilities.currentTransform;
    info.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    for (VkCompositeAlphaFlagBitsKHR alpha :
         {VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR,
          VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR}) {
        if (capabilities.supportedCompositeAlpha & alpha) {
            info.compositeAlpha = alpha;
            break;
        }
    }
    info.clipped = VK_TRUE;
    info.oldSwapchain = vk.swapchain;
    VkSwapchainKHR next = VK_NULL_HANDLE;
    if (!vk_check(vkCreateSwapchainKHR(vk.device, &info, nullptr, &next), "create swapchain")) {
        return false;
    }
    vkDestroySwapchainKHR(vk.device, vk.swapchain, nullptr);
    vk.swapchain = next;
    vk.swap_extent = extent;
    vk_pacing_swapchain(vk);
    vkGetSwapchainImagesKHR(vk.device, vk.swapchain, &count, nullptr);
    vk.swap_images.resize(count);
    vkGetSwapchainImagesKHR(vk.device, vk.swapchain, &count, vk.swap_images.data());
    while (vk.finished.size() < count) {
        VkSemaphoreCreateInfo semaphore{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VkSemaphore made = VK_NULL_HANDLE;
        if (!vk_check(vkCreateSemaphore(vk.device, &semaphore, nullptr, &made), "semaphore")) {
            return false;
        }
        vk.finished.push_back(made);
    }
    return true;
}

// what was copied or drawn before is done before the pass, and the pass before what reads it
static void pass_dependencies(VkSubpassDependency (&out)[2]) {
    out[0] = {};
    out[0].srcSubpass = VK_SUBPASS_EXTERNAL;
    out[0].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                          VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT |
                          VK_PIPELINE_STAGE_TRANSFER_BIT;
    out[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                          VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                          VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    out[0].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_TRANSFER_WRITE_BIT |
                           VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    out[0].dstAccessMask =
        VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
        VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    out[1] = {};
    out[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    out[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    out[1].dstStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    out[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    out[1].dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_SHADER_READ_BIT;
}

// a pass for scenes: colour and depth cleared, the samples resolved to one a pixel, left to be copied
// or (one sample a pixel) for the shaders to read. `part` 1 keeps the samples and depth for a part 2 to go on from (the
// screen copy is made between them)
static bool make_scene_pass(VulkanState& vk, bool read_by_shaders, VkRenderPass& out, int part = 0) {
    const VkImageLayout final = read_by_shaders ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
                                                : VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    const VkSampleCountFlagBits samples = read_by_shaders ? VK_SAMPLE_COUNT_1_BIT : vk.samples;
    const bool many = samples != VK_SAMPLE_COUNT_1_BIT;
    const bool keep = part == 1, resume = part == 2;
    VkAttachmentDescription attachments[3]{};
    attachments[0].format = colour_format;
    attachments[0].samples = samples;
    attachments[0].loadOp = resume ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR;
    attachments[0].storeOp =
        many && !keep ? VK_ATTACHMENT_STORE_OP_DONT_CARE : VK_ATTACHMENT_STORE_OP_STORE;
    attachments[0].initialLayout = !resume ? VK_IMAGE_LAYOUT_UNDEFINED
                                   : many  ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
                                           : VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    attachments[0].finalLayout =
        many ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL : final;
    attachments[1].format = depth_format;
    attachments[1].samples = samples;
    attachments[1].loadOp = resume ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR;
    attachments[1].storeOp = keep ? VK_ATTACHMENT_STORE_OP_STORE : VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachments[1].initialLayout =
        resume ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;
    attachments[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    attachments[2].format = colour_format;
    attachments[2].samples = VK_SAMPLE_COUNT_1_BIT;
    attachments[2].loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    attachments[2].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    attachments[2].finalLayout = final;
    const VkAttachmentReference colour{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    const VkAttachmentReference depth{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    const VkAttachmentReference resolve{2, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colour;
    subpass.pDepthStencilAttachment = &depth;
    subpass.pResolveAttachments = many ? &resolve : nullptr;
    VkSubpassDependency dependencies[2];
    pass_dependencies(dependencies);
    VkRenderPassCreateInfo info{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    info.attachmentCount = many ? 3 : 2;
    info.pAttachments = attachments;
    info.subpassCount = 1;
    info.pSubpasses = &subpass;
    info.dependencyCount = 2;
    info.pDependencies = dependencies;
    return vk_check(vkCreateRenderPass(vk.device, &info, nullptr, &out), "scene pass");
}

// the sprites' pass: drawn over what is there
static bool make_sprite_pass(VulkanState& vk) {
    VkAttachmentDescription attachment{};
    attachment.format = colour_format;
    attachment.samples = VK_SAMPLE_COUNT_1_BIT;
    attachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    attachment.initialLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    attachment.finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    const VkAttachmentReference colour{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colour;
    VkSubpassDependency dependencies[2];
    pass_dependencies(dependencies);
    VkRenderPassCreateInfo info{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    info.attachmentCount = 1;
    info.pAttachments = &attachment;
    info.subpassCount = 1;
    info.pSubpasses = &subpass;
    info.dependencyCount = 2;
    info.pDependencies = dependencies;
    return vk_check(vkCreateRenderPass(vk.device, &info, nullptr, &vk.sprite_pass), "sprite pass");
}

static bool make_framebuffer(VulkanState& vk, VkRenderPass pass, const VkImageView* views,
                             std::uint32_t count, const GpuImage& size, VkFramebuffer& out) {
    VkFramebufferCreateInfo info{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
    info.renderPass = pass;
    info.attachmentCount = count;
    info.pAttachments = views;
    info.width = static_cast<std::uint32_t>(size.width);
    info.height = static_cast<std::uint32_t>(size.height);
    info.layers = 1;
    return vk_check(vkCreateFramebuffer(vk.device, &info, nullptr, &out), "framebuffer");
}

static bool make_targets(VulkanState& vk, int width, int height) {
    const int window_width = static_cast<int>(vk.picture.extent.width);
    const int window_height = static_cast<int>(vk.picture.extent.height);
    const bool many = vk.samples != VK_SAMPLE_COUNT_1_BIT;
    const VkImageUsageFlags drawn = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    const VkImageUsageFlags copied = drawn | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    vk.whole_kept = false;
    if (!vk_create_image(vk, width, height, 1, VK_SAMPLE_COUNT_1_BIT, colour_format,
                         copied | VK_IMAGE_USAGE_SAMPLED_BIT, vk.scene) ||
        !vk_create_image(vk, width, height, 1, vk.samples, depth_format,
                         VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, vk.depth) ||
        !vk_create_image(vk, width, height, 1, VK_SAMPLE_COUNT_1_BIT, colour_format,
                         VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, vk.whole) ||
        !vk_create_image(vk, width, height, 1, vk.samples, depth_format,
                         VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                             VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                         vk.depth_copy) ||
        !vk_create_image(vk, window_width, window_height, 1, VK_SAMPLE_COUNT_1_BIT, colour_format,
                         copied | VK_IMAGE_USAGE_TRANSFER_DST_BIT, vk.output)) {
        return false;
    }
    if (many && !vk_create_image(vk, width, height, 1, vk.samples, colour_format, drawn,
                                 vk.scene_samples)) {
        return false;
    }
    // the reflections
    const int mirror_width = std::max(width / 2, 1), mirror_height = std::max(height / 2, 1);
    if (!vk_create_image(vk, mirror_width, mirror_height, 1, VK_SAMPLE_COUNT_1_BIT, colour_format,
                         drawn | VK_IMAGE_USAGE_SAMPLED_BIT, vk.mirror) ||
        !vk_create_image(vk, mirror_width, mirror_height, 1, VK_SAMPLE_COUNT_1_BIT, depth_format,
                         VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, vk.mirror_depth) ||
        !vk_create_image(vk, mirror_width, mirror_height, 1, VK_SAMPLE_COUNT_1_BIT, colour_format,
                         VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, vk.copy)) {
        return false;
    }
    const VkImageView mirror_views[2] = {vk.mirror.view, vk.mirror_depth.view};
    const VkImageView scene_views[3] = {many ? vk.scene_samples.view : vk.scene.view, vk.depth.view,
                                        vk.scene.view};
    return make_framebuffer(vk, vk.scene_pass, scene_views, many ? 3 : 2, vk.scene,
                            vk.scene_framebuffer) &&
           make_framebuffer(vk, vk.mirror_pass, mirror_views, 2, vk.mirror,
                            vk.mirror_framebuffer) &&
           make_framebuffer(vk, vk.sprite_pass, &vk.output.view, 1, vk.output,
                            vk.sprite_framebuffer);
}

// the shared many samples and depth are as big as a made picture may be
static constexpr int made_most = 640; // game 2's flat mirror: the EFB's 640x448

bool vk_fit_made(VulkanState& vk, int slot, int width, int height) {
    if (slot < 0 || slot >= max_made_pictures || width < 1 || height < 1 || width > made_most ||
        height > made_most) {
        return false;
    }
    GpuImage& made = vk.made[slot];
    if (made.image && made.width == width && made.height == height) {
        return true;
    }
    const VkImageUsageFlags drawn = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    if (!vk.made_depth.image &&
        !vk_create_image(vk, made_most, made_most, 1, VK_SAMPLE_COUNT_1_BIT, depth_format,
                         VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, vk.made_depth)) {
        return false;
    }
    // the frame in flight is done: the old one goes now, and the sets that named it
    vkDestroyFramebuffer(vk.device, vk.made_framebuffers[slot], nullptr);
    vk.made_framebuffers[slot] = VK_NULL_HANDLE;
    vk_destroy_image(vk, made);
    const TextureId named[1] = {made_slot(slot)};
    vk_forget_sets(vk, named);
    if (!vk_create_image(vk, width, height, 1, VK_SAMPLE_COUNT_1_BIT, colour_format,
                         drawn | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, made)) {
        return false;
    }
    const VkImageView views[2] = {made.view, vk.made_depth.view};
    if (!make_framebuffer(vk, vk.mirror_pass, views, 2, made, vk.made_framebuffers[slot])) {
        return false;
    }
    // read before it is first drawn: black (with the uploads, before this frame)
    VkCommandBuffer command = vk_upload_commands(vk);
    vk_barrier(command, made.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    const VkClearColorValue black{};
    const VkImageSubresourceRange range{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCmdClearColorImage(command, made.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &black, 1, &range);
    vk_barrier(command, made.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
               VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    return true;
}

static void destroy_images(VulkanState& vk) {
    vk.scene_picture_view = VK_NULL_HANDLE; // scene_picture's set is written again
    for (int slot = 0; slot < max_made_pictures; ++slot) {
        vkDestroyFramebuffer(vk.device, vk.made_framebuffers[slot], nullptr);
        vk.made_framebuffers[slot] = VK_NULL_HANDLE;
        vk_destroy_image(vk, vk.made[slot]);
    }
    vk_destroy_image(vk, vk.made_depth);
    vkDestroyFramebuffer(vk.device, vk.scene_framebuffer, nullptr);
    vkDestroyFramebuffer(vk.device, vk.sprite_framebuffer, nullptr);
    vkDestroyFramebuffer(vk.device, vk.mirror_framebuffer, nullptr);
    vk.scene_framebuffer = vk.sprite_framebuffer = vk.mirror_framebuffer = VK_NULL_HANDLE;
    for (GpuImage* image : {&vk.scene_samples, &vk.depth, &vk.scene, &vk.output, &vk.mirror_depth, &vk.mirror,
                            &vk.copy, &vk.whole, &vk.depth_copy}) {
        vk_destroy_image(vk, *image);
    }
}

void vk_destroy_targets(VulkanState& vk) {
    destroy_images(vk);
    vkDestroyRenderPass(vk.device, vk.scene_pass, nullptr);
    vkDestroyRenderPass(vk.device, vk.mirror_pass, nullptr);
    vkDestroyRenderPass(vk.device, vk.sprite_pass, nullptr);
    vkDestroyRenderPass(vk.device, vk.scene_split_pass, nullptr);
    vkDestroyRenderPass(vk.device, vk.scene_resume_pass, nullptr);
}

bool vk_fit_window(VulkanState& vk) {
    // the window's pixels: the surface's size, or SDL's when the surface leaves it to us
    int window_width = 0, window_height = 0;
    SDL_GetWindowSizeInPixels(vk.window, &window_width, &window_height);
    VkSurfaceCapabilitiesKHR capabilities;
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(vk.physical, vk.surface, &capabilities);
    VkExtent2D extent = capabilities.currentExtent;
    if (extent.width == UINT32_MAX) {
        extent = {static_cast<std::uint32_t>(std::max(window_width, 1)),
                  static_cast<std::uint32_t>(std::max(window_height, 1))};
    }
    if (!vk.swap_stale && extent.width == vk.swap_extent.width &&
        extent.height == vk.swap_extent.height) {
        return true;
    }
    if (extent.width == 0 || extent.height == 0) {
        return true; // minimised: drawn again when it has a size
    }
    // the pending uploads may name targets about to go (a made picture's clear): run first
    if (VkCommandBuffer uploads = vk_end_uploads(vk)) {
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &uploads;
        vkQueueSubmit(vk.queue, 1, &submit, VK_NULL_HANDLE);
    }
    vkDeviceWaitIdle(vk.device);
    vk_uploads_done(vk);
    if (!make_swapchain(vk, capabilities, extent)) {
        return false;
    }
    vk.swap_stale = false;

    // the passes, again when the samples a pixel change
    // the count asked, else the next the device has above it (lavapipe has no 2x), else below
    int samples = 1;
    for (int count = 1; count <= 8; count *= 2) {
        const bool has = vk.sample_counts & static_cast<VkSampleCountFlags>(count);
        if (has && (count <= vk.options.msaa || samples < vk.options.msaa)) {
            samples = count;
        }
    }
    if (!vk.scene_pass || samples != static_cast<int>(vk.samples)) {
        std::vector<std::uint32_t> used;
        for (const auto& [bits, pipeline] : vk.pipelines) {
            used.push_back(bits);
        }
        vk.samples = static_cast<VkSampleCountFlagBits>(samples);
        vk_destroy_pipelines(vk);
        vkDestroyRenderPass(vk.device, vk.scene_pass, nullptr);
        vkDestroyRenderPass(vk.device, vk.mirror_pass, nullptr);
        vkDestroyRenderPass(vk.device, vk.sprite_pass, nullptr);
        vkDestroyRenderPass(vk.device, vk.scene_split_pass, nullptr);
        vkDestroyRenderPass(vk.device, vk.scene_resume_pass, nullptr);
        if (!make_scene_pass(vk, false, vk.scene_pass) ||
            !make_scene_pass(vk, true, vk.mirror_pass) || !make_sprite_pass(vk) ||
            !make_scene_pass(vk, false, vk.scene_split_pass, 1) ||
            !make_scene_pass(vk, false, vk.scene_resume_pass, 2)) {
            return false;
        }
        vk_remake_pipelines(vk, used);
    }

    // the pictures, the size of the window's part they fill
    const PictureBox box = picture_box(static_cast<int>(extent.width), static_cast<int>(extent.height), vk.options.box43);
    vk.picture = {{box.x, box.y}, {static_cast<std::uint32_t>(box.width), static_cast<std::uint32_t>(box.height)}};
    int width = 1, height = 1;
    scene_pixels(box.width, box.height, vk.options.render_scale, width, height);
    width = std::clamp(width, 1, 8192);
    height = std::clamp(height, 1, 8192);
    destroy_images(vk);
    if (vk.texture_pool) { // sets that named screen_copy's old picture
        vk_forget_textures(vk);
    }
    return make_targets(vk, width, height);
}

void renderer_set_options(Renderer& renderer, const RenderOptions& options) {
    VulkanState& vk = *renderer.vk;
    const RenderOptions old = vk.options;
    renderer.options = vk.options = options;
    if (old.vsync != options.vsync || old.render_scale != options.render_scale ||
        old.msaa != options.msaa || old.box43 != options.box43) {
        vk.swap_stale = true;
    }
    if (old.anisotropy != options.anisotropy) {
        vkDeviceWaitIdle(vk.device);
        vk_forget_textures(vk);
    }
}

// the frame just drawn, once the GPU is done with it
bool vk_save_capture(VulkanState& vk, const std::string& path) {
    const GpuImage& from = vk.output;
    const VkDeviceSize size = static_cast<VkDeviceSize>(from.width) * from.height * 4;
    GpuBuffer readback;
    if (!vk_create_mapped_buffer(vk, size, VK_BUFFER_USAGE_TRANSFER_DST_BIT, readback)) {
        return false;
    }
    VkCommandBuffer command = vk_begin_once(vk);
    VkBufferImageCopy copy{};
    copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    copy.imageExtent = {static_cast<std::uint32_t>(from.width),
                        static_cast<std::uint32_t>(from.height), 1};
    vkCmdCopyImageToBuffer(command, from.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                           readback.buffer, 1, &copy);
    bool ok = vk_end_once(vk, command);
    if (ok) {
        // opaque, the way the screen shows it
        auto* pixels = static_cast<std::uint8_t*>(readback.mapped);
        for (VkDeviceSize i = 3; i < size; i += 4) {
            pixels[i] = 255;
        }
        SDL_Surface* surface = SDL_CreateSurfaceFrom(
            from.width, from.height, SDL_PIXELFORMAT_RGBA32, pixels, from.width * 4);
        ok = surface && SDL_SavePNG(surface, path.c_str());
        SDL_DestroySurface(surface);
    }
    vk_destroy_buffer(vk, readback);
    return ok;
}
