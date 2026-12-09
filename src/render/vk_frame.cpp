// One frame, from the lists to the window.
#include "render/vk_internal.hpp"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cstring>

bool vk_fill_buffer(VulkanState& vk, const void* data, VkDeviceSize size, VkBufferUsageFlags usage,
                    GpuBuffer& buffer) {
    if (size > buffer.size || !buffer.buffer) {
        vk_destroy_buffer(vk, buffer);
        const VkDeviceSize room = std::max<VkDeviceSize>(size * 2, 64 * 1024);
        if (!vk_create_mapped_buffer(vk, room, usage, buffer)) {
            return false;
        }
    }
    if (size) {
        std::memcpy(buffer.mapped, data, size);
    }
    return true;
}

// how long the last frame took the GPU
static void read_timestamps(VulkanState& vk) {
    if (!vk.timestamps_written) {
        return;
    }
    vk.timestamps_written = false;
    std::uint64_t ticks[2];
    if (vkGetQueryPoolResults(vk.device, vk.timestamps, 0, 2, sizeof ticks, ticks, sizeof ticks[0],
                              VK_QUERY_RESULT_64_BIT) == VK_SUCCESS) {
        vk.gpu_ns =
            static_cast<double>((ticks[1] - ticks[0]) & vk.timestamp_mask) * vk.timestamp_period;
    }
}

// all of `from` over `to`'s rectangle
static void blit(VulkanState& vk, VkImage from, int from_width, int from_height, VkImage to, VkRect2D onto) {
    VkImageBlit area{};
    area.srcSubresource = area.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    area.srcOffsets[1] = {from_width, from_height, 1};
    area.dstOffsets[0] = {onto.offset.x, onto.offset.y, 0};
    area.dstOffsets[1] = {onto.offset.x + static_cast<int>(onto.extent.width),
                          onto.offset.y + static_cast<int>(onto.extent.height), 1};
    const bool same = from_width == static_cast<int>(onto.extent.width) &&
                      from_height == static_cast<int>(onto.extent.height);
    vkCmdBlitImage(vk.command, from, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, to,
                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &area,
                   same ? VK_FILTER_NEAREST : VK_FILTER_LINEAR);
}

// the last frame's depth probes, now that it is done: seen where any of a square's samples were nearer
// than what was there. decomp2: zpeek.c
static void read_probes(VulkanState& vk) {
    const int count = vk.probes_in_flight;
    vk.probes_in_flight = 0;
    if (count == 0) {
        vk.probe_answers.count = 0;
        return;
    }
    std::uint32_t results[max_probes][2] = {}; // samples passed, available
    const VkResult got = vkGetQueryPoolResults(vk.device, vk.probes, 0, static_cast<std::uint32_t>(count),
                                               sizeof results, results, sizeof results[0],
                                               VK_QUERY_RESULT_WITH_AVAILABILITY_BIT);
    if (got != VK_SUCCESS && got != VK_NOT_READY) {
        return;
    }
    ProbeAnswers& answers = vk.probe_answers;
    answers.count = 0;
    for (int i = 0; i < count; ++i) {
        if (results[i][1] != 0) {
            answers.keys[answers.count] = vk.probe_keys_in_flight[i];
            answers.seen[answers.count] = results[i][0] != 0;
            answers.count += 1;
        }
    }
}

const ProbeAnswers& renderer_probes(const Renderer& renderer) {
    return renderer.vk->probe_answers;
}

// the scenes as drawn so far, at half the size, for what shows screen_copy
static void copy_screen(VulkanState& vk) {
    vk_barrier(vk.command, vk.copy.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkImageBlit area{};
    area.srcSubresource = area.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    area.srcOffsets[1] = {vk.scene.width, vk.scene.height, 1};
    area.dstOffsets[1] = {vk.copy.width, vk.copy.height, 1};
    vkCmdBlitImage(vk.command, vk.scene.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, vk.copy.image,
                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &area, VK_FILTER_LINEAR);
    vk_barrier(vk.command, vk.copy.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
               VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}

static void depth_barrier(VkCommandBuffer command, VkImage image, VkImageLayout from, VkImageLayout to) {
    VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    barrier.oldLayout = from;
    barrier.newLayout = to;
    barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1};
    barrier.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
    vkCmdPipelineBarrier(command, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0,
                         nullptr, 0, nullptr, 1, &barrier);
}

// the scenes as drawn so far, whole, and their depth, for what shows screen_whole
static void copy_whole(VulkanState& vk) {
    vk_barrier(vk.command, vk.whole.image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
               VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkImageCopy area{};
    area.srcSubresource = area.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    area.extent = {static_cast<std::uint32_t>(vk.scene.width), static_cast<std::uint32_t>(vk.scene.height), 1};
    vkCmdCopyImage(vk.command, vk.scene.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, vk.whole.image,
                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &area);
    vk_barrier(vk.command, vk.whole.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
               VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    depth_barrier(vk.command, vk.depth.image, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
                  VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    depth_barrier(vk.command, vk.depth_copy.image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                  VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    area.srcSubresource = area.dstSubresource = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 0, 1};
    vkCmdCopyImage(vk.command, vk.depth.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, vk.depth_copy.image,
                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &area);
    depth_barrier(vk.command, vk.depth_copy.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                  VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    depth_barrier(vk.command, vk.depth.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                  VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
}

static void record_frame(VulkanState& vk, const Frame& frame, const SceneList& list,
                         const std::vector<std::vector<ShapeDraw>>& scene_shapes,
                         VkImage swap_image) {
    vkResetCommandBuffer(vk.command, 0);
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    vkBeginCommandBuffer(vk.command, &begin);
    if (vk.timestamps) {
        vkCmdResetQueryPool(vk.command, vk.timestamps, 0, 2);
        vkCmdWriteTimestamp(vk.command, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, vk.timestamps, 0);
    }
    vkCmdResetQueryPool(vk.command, vk.probes, 0, max_probes);
    // the quads' sets name the whole copy and its depth, copied or not; a kept copy stays
    if (!(list.keep_whole && vk.whole_kept)) {
        vk_barrier(vk.command, vk.whole.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    depth_barrier(vk.command, vk.depth_copy.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

    // the scenes' own pictures
    VkClearValue clears[2]{};
    VkRenderPassBeginInfo pass{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    pass.clearValueCount = 2;
    pass.pClearValues = clears;
    const std::span<const Scene* const> scenes(list.scenes);
    vk.one_sample = true;
    for (std::size_t slot = 0; slot < list.pictures; ++slot) {
        const GpuImage& made = vk.made[slot];
        pass.renderPass = vk.mirror_pass;
        pass.framebuffer = vk.made_framebuffers[slot];
        pass.renderArea.extent = {static_cast<std::uint32_t>(made.width),
                                  static_cast<std::uint32_t>(made.height)};
        vkCmdBeginRenderPass(vk.command, &pass, VK_SUBPASS_CONTENTS_INLINE);
        vk_record_scenes(vk, scenes.subspan(slot, 1), made, std::span(scene_shapes).subspan(slot, 1),
                         slot);
        vkCmdEndRenderPass(vk.command);
    }

    // what the mirrors show
    const std::size_t reflections = list.reflections;
    const std::size_t before = list.pictures + reflections;
    if (reflections > 0) {
        pass.renderPass = vk.mirror_pass;
        pass.framebuffer = vk.mirror_framebuffer;
        pass.renderArea.extent = {static_cast<std::uint32_t>(vk.mirror.width),
                                  static_cast<std::uint32_t>(vk.mirror.height)};
        vkCmdBeginRenderPass(vk.command, &pass, VK_SUBPASS_CONTENTS_INLINE);
        vk_record_scenes(vk, scenes.subspan(list.pictures, reflections), vk.mirror,
                         std::span(scene_shapes).subspan(list.pictures, reflections), list.pictures);
        vkCmdEndRenderPass(vk.command);
    } else {
        // not drawn, but the shaders' sets name it
        vk_barrier(vk.command, vk.mirror.image, VK_IMAGE_LAYOUT_UNDEFINED,
                   VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }

    // the scenes
    vk.one_sample = false;
    // (in two around the screen copy, if something shows it)
    pass.renderPass = list.copies ? vk.scene_split_pass : vk.scene_pass;
    pass.framebuffer = vk.scene_framebuffer;
    pass.renderArea.extent = {static_cast<std::uint32_t>(vk.scene.width),
                              static_cast<std::uint32_t>(vk.scene.height)};
    vkCmdBeginRenderPass(vk.command, &pass, VK_SUBPASS_CONTENTS_INLINE);
    vk_record_scenes(vk, scenes.subspan(before), vk.scene, std::span(scene_shapes).subspan(before), before,
                     list.copies ? 1 : 0);
    vkCmdEndRenderPass(vk.command);
    if (list.copies) {
        copy_screen(vk);
        if (list.whole && !(list.keep_whole && vk.whole_kept)) {
            copy_whole(vk);
            vk.whole_kept = true;
        }
        pass.renderPass = vk.scene_resume_pass;
        vkCmdBeginRenderPass(vk.command, &pass, VK_SUBPASS_CONTENTS_INLINE);
        vk_record_scenes(vk, scenes.subspan(before), vk.scene, std::span(scene_shapes).subspan(before),
                         before, 2);
        vkCmdEndRenderPass(vk.command);
    }

    // scaled to the window, and the sprites over them
    vk_barrier(vk.command, vk.output.image, VK_IMAGE_LAYOUT_UNDEFINED,
               VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    blit(vk, vk.scene.image, vk.scene.width, vk.scene.height, vk.output.image, {{0, 0}, vk.picture.extent});
    vk_barrier(vk.command, vk.scene.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
               VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    pass.renderPass = vk.sprite_pass;
    pass.framebuffer = vk.sprite_framebuffer;
    pass.renderArea.extent = vk.picture.extent;
    vkCmdBeginRenderPass(vk.command, &pass, VK_SUBPASS_CONTENTS_INLINE);
    vk_record_sprites(vk, frame);
    vkCmdEndRenderPass(vk.command);

    // to the window
    vk_barrier(vk.command, swap_image, VK_IMAGE_LAYOUT_UNDEFINED,
               VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    if (vk.picture.extent.width != vk.swap_extent.width || vk.picture.extent.height != vk.swap_extent.height) {
        // the bars round the 4:3 box
        const VkClearColorValue black = {{0, 0, 0, 1}};
        const VkImageSubresourceRange all = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        vkCmdClearColorImage(vk.command, swap_image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &black, 1, &all);
    }
    blit(vk, vk.output.image, vk.output.width, vk.output.height, swap_image, vk.picture);
    vk_barrier(vk.command, swap_image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
               VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    if (vk.timestamps) {
        vkCmdWriteTimestamp(vk.command, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, vk.timestamps, 1);
        vk.timestamps_written = true;
    }
    vkEndCommandBuffer(vk.command);
}

bool renderer_draw(Renderer& renderer, const Frame& frame, const std::string& capture) {
    VulkanState& vk = *renderer.vk;
    if (SDL_GetWindowFlags(vk.window) & SDL_WINDOW_MINIMIZED) {
        vk.waited_ns = 10'000'000;
        SDL_Delay(10);
        return true;
    }

    // one frame in flight: the last one done before this one's buffers are written, so input is
    // never more than a frame from the screen
    std::uint64_t wait_start = SDL_GetTicksNS();
    if (!vk_check(vkWaitForFences(vk.device, 1, &vk.fence, VK_TRUE, UINT64_MAX), "wait frame")) {
        return false;
    }
    vk.waited_ns = static_cast<double>(SDL_GetTicksNS() - wait_start);
    read_timestamps(vk);
    read_probes(vk);
    vk_uploads_done(vk);
    if (!vk_fit_window(vk)) {
        return false;
    }
    vk_release_freed(vk);
    renderer.width = static_cast<int>(vk.picture.extent.width);
    renderer.height = static_cast<int>(vk.picture.extent.height);

    // the frame's data
    std::vector<std::vector<ShapeDraw>> scene_shapes;
    SceneList list;
    if (!vk_prepare_scenes(vk, frame, list, scene_shapes) || !vk_prepare_sprites(vk, frame)) {
        return false;
    }

    // the window's next image
    std::uint32_t image = 0;
    wait_start = SDL_GetTicksNS();
    const VkResult acquired = vkAcquireNextImageKHR(vk.device, vk.swapchain, UINT64_MAX,
                                                    vk.acquired, VK_NULL_HANDLE, &image);
    vk.waited_ns += static_cast<double>(SDL_GetTicksNS() - wait_start);
    if (acquired == VK_ERROR_OUT_OF_DATE_KHR) {
        vk.swap_stale = true;
        return true;
    }
    if (acquired != VK_SUCCESS && acquired != VK_SUBOPTIMAL_KHR) {
        return vk_check(acquired, "acquire");
    }

    // draw: the uploads first, in the same submit and under the same fence
    vkResetFences(vk.device, 1, &vk.fence);
    record_frame(vk, frame, list, scene_shapes, vk.swap_images[image]);
    VkCommandBuffer uploads = vk_end_uploads(vk);
    const VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    VkSubmitInfo submits[2]{{VK_STRUCTURE_TYPE_SUBMIT_INFO}, {VK_STRUCTURE_TYPE_SUBMIT_INFO}};
    submits[0].commandBufferCount = 1;
    submits[0].pCommandBuffers = &uploads;
    VkSubmitInfo& submit = submits[uploads ? 1 : 0];
    submit.waitSemaphoreCount = 1;
    submit.pWaitSemaphores = &vk.acquired;
    submit.pWaitDstStageMask = &wait_stage;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &vk.command;
    submit.signalSemaphoreCount = 1;
    submit.pSignalSemaphores = &vk.finished[image];
    if (!vk_check(vkQueueSubmit(vk.queue, uploads ? 2 : 1, submits, vk.fence), "submit frame")) {
        return false;
    }
    vk_freed_submitted(vk);
    vk.probes_in_flight = vk.probe_count;
    std::copy_n(vk.probe_keys, vk.probe_count, vk.probe_keys_in_flight);

    // show
    VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    present.waitSemaphoreCount = 1;
    present.pWaitSemaphores = &vk.finished[image];
    present.swapchainCount = 1;
    present.pSwapchains = &vk.swapchain;
    present.pImageIndices = &image;
    const VkResult presented = vk_pacing_present(vk, present);
    if (presented == VK_ERROR_OUT_OF_DATE_KHR || presented == VK_SUBOPTIMAL_KHR) {
        vk.swap_stale = true;
    } else if (presented != VK_SUCCESS) {
        return vk_check(presented, "present");
    }

    if (capture.empty()) {
        return true;
    }
    return vk_check(vkWaitForFences(vk.device, 1, &vk.fence, VK_TRUE, UINT64_MAX), "wait frame") &&
           vk_save_capture(vk, capture);
}
