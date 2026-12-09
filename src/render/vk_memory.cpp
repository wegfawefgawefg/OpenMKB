// GPU memory: big blocks that buffers and images are placed in, and the staging ring uploads are
// copied from. A vkAllocateMemory is a trip to the driver's kernel, too slow for a texture apiece.
#include "render/vk_internal.hpp"

#include <SDL3/SDL.h>
#include <algorithm>

static constexpr VkDeviceSize block_size = 64ull << 20;
static constexpr VkDeviceSize staging_size = 64ull << 20;
static constexpr VkDeviceSize staging_align = 256; // over any copy's offset alignment

static std::uint32_t memory_type(const VulkanState& vk, std::uint32_t bits, VkMemoryPropertyFlags flags) {
    const VkPhysicalDeviceMemoryProperties& memory = vk.memory_properties;
    for (std::uint32_t i = 0; i < memory.memoryTypeCount; ++i) {
        if ((bits & (1u << i)) && (memory.memoryTypes[i].propertyFlags & flags) == flags) {
            return i;
        }
    }
    return 0;
}

static VkDeviceSize align_up(VkDeviceSize at, VkDeviceSize alignment) {
    return alignment > 1 ? (at + alignment - 1) / alignment * alignment : at;
}

// a new block, in a slot given back if there is one; mapped when its type can be (lavapipe's
// device-local memory is host-visible too, so a type's blocks are all mapped or none)
static int add_block(VulkanState& vk, std::uint32_t type, bool images, bool alone, VkDeviceSize size) {
    const bool mapped = vk.memory_properties.memoryTypes[type].propertyFlags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
    VkMemoryAllocateInfo allocate{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    allocate.allocationSize = size;
    allocate.memoryTypeIndex = type;
    MemoryBlock block;
    if (!vk_check(vkAllocateMemory(vk.device, &allocate, nullptr, &block.memory), "memory")) {
        return -1;
    }
    if (mapped && !vk_check(vkMapMemory(vk.device, block.memory, 0, size, 0, &block.mapped), "map memory")) {
        vkFreeMemory(vk.device, block.memory, nullptr);
        return -1;
    }
    block.type = type;
    block.images = images;
    block.alone = alone;
    block.size = size;
    block.free.push_back({0, size});
    for (std::size_t i = 0; i < vk.blocks.size(); ++i) {
        if (!vk.blocks[i].memory) {
            vk.blocks[i] = std::move(block);
            return static_cast<int>(i);
        }
    }
    vk.blocks.push_back(std::move(block));
    return static_cast<int>(vk.blocks.size()) - 1;
}

// the first free range that fits, cut from its block
static bool take_range(MemoryBlock& block, const VkMemoryRequirements& needs, VkDeviceSize& out) {
    for (std::size_t i = 0; i < block.free.size(); ++i) {
        MemoryRange& range = block.free[i];
        const VkDeviceSize at = align_up(range.offset, needs.alignment);
        if (at + needs.size > range.offset + range.size) {
            continue;
        }
        const VkDeviceSize end = range.offset + range.size;
        const MemoryRange before{range.offset, at - range.offset};
        const MemoryRange after{at + needs.size, end - at - needs.size};
        block.free.erase(block.free.begin() + static_cast<std::ptrdiff_t>(i));
        if (after.size > 0) {
            block.free.insert(block.free.begin() + static_cast<std::ptrdiff_t>(i), after);
        }
        if (before.size > 0) {
            block.free.insert(block.free.begin() + static_cast<std::ptrdiff_t>(i), before);
        }
        block.used += needs.size;
        out = at;
        return true;
    }
    return false;
}

static bool allocate(VulkanState& vk, const VkMemoryRequirements& needs, VkMemoryPropertyFlags flags,
                     bool images, GpuMemory& out) {
    const std::uint32_t type = memory_type(vk, needs.memoryTypeBits, flags);
    int found = -1;
    VkDeviceSize offset = 0;
    // a big one (a target, a long load's staging) gets a block to itself
    if (needs.size > block_size / 2) {
        found = add_block(vk, type, images, true, needs.size);
    } else {
        for (std::size_t i = 0; i < vk.blocks.size() && found < 0; ++i) {
            MemoryBlock& block = vk.blocks[i];
            if (block.memory && !block.alone && block.type == type && block.images == images &&
                block.size - block.used >= needs.size && take_range(block, needs, offset)) {
                found = static_cast<int>(i);
            }
        }
        if (found >= 0) {
            out = {found, offset, needs.size};
            return true;
        }
        found = add_block(vk, type, images, false, block_size);
    }
    if (found < 0 || !take_range(vk.blocks[static_cast<std::size_t>(found)], needs, offset)) {
        return false;
    }
    out = {found, offset, needs.size};
    return true;
}

// its range back to the block; a block left empty is given back, unless it's the last of its kind
static void release(VulkanState& vk, GpuMemory& memory) {
    if (memory.block < 0) {
        return;
    }
    MemoryBlock& block = vk.blocks[static_cast<std::size_t>(memory.block)];
    auto at = std::lower_bound(block.free.begin(), block.free.end(), memory.offset,
                               [](const MemoryRange& range, VkDeviceSize offset) { return range.offset < offset; });
    at = block.free.insert(at, {memory.offset, memory.size});
    // joined to its neighbours
    if (at + 1 != block.free.end() && at->offset + at->size == (at + 1)->offset) {
        at->size += (at + 1)->size;
        block.free.erase(at + 1);
    }
    if (at != block.free.begin() && (at - 1)->offset + (at - 1)->size == at->offset) {
        (at - 1)->size += at->size;
        block.free.erase(at);
    }
    block.used -= memory.size;
    memory = {};
    if (block.used > 0) {
        return;
    }
    int same = 0;
    for (const MemoryBlock& other : vk.blocks) {
        same += other.memory && !other.alone && other.type == block.type && other.images == block.images;
    }
    if (block.alone || same > 1) {
        vkFreeMemory(vk.device, block.memory, nullptr);
        block = {};
    }
}

void vk_free_memory(VulkanState& vk) {
    for (MemoryBlock& block : vk.blocks) {
        vkFreeMemory(vk.device, block.memory, nullptr);
    }
    vk.blocks.clear();
}

bool vk_create_buffer(VulkanState& vk, VkDeviceSize size, VkBufferUsageFlags usage,
                      VkMemoryPropertyFlags flags, GpuBuffer& out) {
    VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    info.size = size;
    info.usage = usage;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (!vk_check(vkCreateBuffer(vk.device, &info, nullptr, &out.buffer), "create buffer")) {
        return false;
    }
    VkMemoryRequirements needs;
    vkGetBufferMemoryRequirements(vk.device, out.buffer, &needs);
    if (!allocate(vk, needs, flags, false, out.memory)) {
        return false;
    }
    const MemoryBlock& block = vk.blocks[static_cast<std::size_t>(out.memory.block)];
    vkBindBufferMemory(vk.device, out.buffer, block.memory, out.memory.offset);
    if (block.mapped) {
        out.mapped = static_cast<std::uint8_t*>(block.mapped) + out.memory.offset;
    }
    out.size = size;
    return true;
}

bool vk_create_mapped_buffer(VulkanState& vk, VkDeviceSize size, VkBufferUsageFlags usage,
                             GpuBuffer& out) {
    const VkMemoryPropertyFlags flags =
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    return vk_create_buffer(vk, size, usage, flags, out);
}

void vk_destroy_buffer(VulkanState& vk, GpuBuffer& buffer) {
    vkDestroyBuffer(vk.device, buffer.buffer, nullptr);
    release(vk, buffer.memory);
    buffer = {};
}

bool vk_create_image(VulkanState& vk, int width, int height, int levels,
                     VkSampleCountFlagBits samples, VkFormat format, VkImageUsageFlags usage,
                     GpuImage& out) {
    out.width = width;
    out.height = height;
    VkImageCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    info.imageType = VK_IMAGE_TYPE_2D;
    info.format = format;
    info.extent = {static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height), 1};
    info.mipLevels = static_cast<std::uint32_t>(levels);
    info.arrayLayers = 1;
    info.samples = samples;
    info.tiling = VK_IMAGE_TILING_OPTIMAL;
    info.usage = usage;
    if (!vk_check(vkCreateImage(vk.device, &info, nullptr, &out.image), "create image")) {
        return false;
    }
    VkMemoryRequirements needs;
    vkGetImageMemoryRequirements(vk.device, out.image, &needs);
    if (!allocate(vk, needs, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, true, out.memory)) {
        return false;
    }
    vkBindImageMemory(vk.device, out.image, vk.blocks[static_cast<std::size_t>(out.memory.block)].memory,
                      out.memory.offset);
    const bool depth = usage & VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    view.image = out.image;
    view.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view.format = format;
    view.subresourceRange.aspectMask =
        depth ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
    view.subresourceRange.levelCount = info.mipLevels;
    view.subresourceRange.layerCount = 1;
    return vk_check(vkCreateImageView(vk.device, &view, nullptr, &out.view), "image view");
}

void vk_destroy_image(VulkanState& vk, GpuImage& image) {
    vkDestroyImageView(vk.device, image.view, nullptr);
    vkDestroyImage(vk.device, image.image, nullptr);
    release(vk, image.memory);
    image = {};
}

// the next free bytes of the ring, after what is pending and what the frame in flight reads
static bool ring_take(VulkanState& vk, VkDeviceSize size, VkDeviceSize& at) {
    size = align_up(size, staging_align);
    VkDeviceSize head = vk.staging_head;
    VkDeviceSize skipped = 0;
    if (head + size > vk.staging.size) {
        skipped = vk.staging.size - head; // the end is too short: from the start
        head = 0;
    }
    if (vk.staging_pending + vk.staging_in_flight + skipped + size > vk.staging.size) {
        return false;
    }
    at = head;
    vk.staging_head = head + size;
    vk.staging_pending += skipped + size;
    return true;
}

VkCommandBuffer vk_upload_commands(VulkanState& vk) {
    if (vk.uploads) {
        return vk.uploads;
    }
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vk.uploads = vk.upload_commands[vk.upload_index];
    vkBeginCommandBuffer(vk.uploads, &begin);
    return vk.uploads;
}

bool vk_stage(VulkanState& vk, const void* data, VkDeviceSize size, VkBuffer& buffer, VkDeviceSize& offset) {
    if (!vk.staging.buffer &&
        !vk_create_mapped_buffer(vk, staging_size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, vk.staging)) {
        return false;
    }
    if (ring_take(vk, size, offset)) {
        buffer = vk.staging.buffer;
    } else {
        // more than the ring holds in one frame: a buffer of its own, given back after the frame
        GpuBuffer& extra = vk.staging_extra.emplace_back();
        if (!vk_create_mapped_buffer(vk, size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, extra)) {
            vk.staging_extra.pop_back();
            return false;
        }
        buffer = extra.buffer;
        offset = 0;
    }
    const GpuBuffer& into = buffer == vk.staging.buffer ? vk.staging : vk.staging_extra.back();
    SDL_memcpy(static_cast<std::uint8_t*>(into.mapped) + offset, data, size);
    vk_upload_commands(vk);
    return true;
}

VkCommandBuffer vk_end_uploads(VulkanState& vk) {
    VkCommandBuffer command = vk.uploads;
    if (command) {
        // what was copied is there for every later read
        VkMemoryBarrier barrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT;
        vkCmdPipelineBarrier(command, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 1,
                             &barrier, 0, nullptr, 0, nullptr);
        vkEndCommandBuffer(command);
        vk.uploads = VK_NULL_HANDLE;
        vk.upload_index ^= 1;
    }
    // the ring's pending bytes and the extra buffers are the frame's now
    vk.staging_in_flight = vk.staging_pending;
    vk.staging_pending = 0;
    vk.staging_extra_in_flight.insert(vk.staging_extra_in_flight.end(), vk.staging_extra.begin(),
                                      vk.staging_extra.end());
    vk.staging_extra.clear();
    return command;
}

void vk_uploads_done(VulkanState& vk) {
    vk.staging_in_flight = 0;
    for (GpuBuffer& extra : vk.staging_extra_in_flight) {
        vk_destroy_buffer(vk, extra);
    }
    vk.staging_extra_in_flight.clear();
}
