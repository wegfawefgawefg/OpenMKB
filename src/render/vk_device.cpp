// The Vulkan device, its frame's objects, and one-off command buffers.
#include "render/vk_internal.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

#include <string_view>

bool vk_check(VkResult result, const char* what) {
    if (result == VK_SUCCESS) {
        return true;
    }
    return SDL_SetError("Vulkan %s failed (%d)", what, static_cast<int>(result));
}

void vk_barrier(VkCommandBuffer command, VkImage image, VkImageLayout from, VkImageLayout to,
                int levels) {
    VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    barrier.oldLayout = from;
    barrier.newLayout = to;
    barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, static_cast<std::uint32_t>(levels), 0,
                                1};
    barrier.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
    vkCmdPipelineBarrier(command, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                         VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, nullptr, 0, nullptr, 1,
                         &barrier);
}

VkCommandBuffer vk_begin_once(VulkanState& vk) {
    VkCommandBufferAllocateInfo allocate{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    allocate.commandPool = vk.pool;
    allocate.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocate.commandBufferCount = 1;
    VkCommandBuffer command = VK_NULL_HANDLE;
    vkAllocateCommandBuffers(vk.device, &allocate, &command);
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(command, &begin);
    return command;
}

bool vk_end_once(VulkanState& vk, VkCommandBuffer command) {
    vkEndCommandBuffer(command);
    VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &command;
    const bool ok = vk_check(vkQueueSubmit(vk.queue, 1, &submit, VK_NULL_HANDLE), "submit") &&
                    vk_check(vkQueueWaitIdle(vk.queue), "wait");
    vkFreeCommandBuffers(vk.device, vk.pool, 1, &command);
    return ok;
}

static bool create_instance(VulkanState& vk) {
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "OpenMKB";
    app.apiVersion = VK_API_VERSION_1_1; // for the negative viewport height
    VkInstanceCreateInfo instance{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    instance.pApplicationInfo = &app;
    instance.ppEnabledExtensionNames =
        SDL_Vulkan_GetInstanceExtensions(&instance.enabledExtensionCount);
    // OPENMKB_VK_VALIDATION=1: the validation layer's complaints on stdout
    const char* validation = "VK_LAYER_KHRONOS_validation";
    if (SDL_getenv("OPENMKB_VK_VALIDATION")) {
        instance.enabledLayerCount = 1;
        instance.ppEnabledLayerNames = &validation;
    }
    return vk_check(vkCreateInstance(&instance, nullptr, &vk.instance), "create instance");
}

// a discrete GPU over an integrated one over a CPU one, with a queue that draws and presents
static bool pick_device(VulkanState& vk) {
    std::uint32_t count = 0;
    vkEnumeratePhysicalDevices(vk.instance, &count, nullptr);
    std::vector<VkPhysicalDevice> devices(count);
    vkEnumeratePhysicalDevices(vk.instance, &count, devices.data());
    int best = 0;
    for (VkPhysicalDevice device : devices) {
        VkPhysicalDeviceProperties properties;
        vkGetPhysicalDeviceProperties(device, &properties);
        int rank = 1;
        if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
            rank = 3;
        } else if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) {
            rank = 2;
        }
        std::uint32_t queue_count = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(device, &queue_count, nullptr);
        std::vector<VkQueueFamilyProperties> queues(queue_count);
        vkGetPhysicalDeviceQueueFamilyProperties(device, &queue_count, queues.data());
        for (std::uint32_t q = 0; q < queue_count; ++q) {
            VkBool32 presents = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(device, q, vk.surface, &presents);
            if (presents && (queues[q].queueFlags & VK_QUEUE_GRAPHICS_BIT) && rank > best) {
                best = rank;
                vk.physical = device;
                vk.family = q;
                const std::uint32_t bits = queues[q].timestampValidBits;
                vk.timestamp_mask = bits >= 64 ? ~0ull : (1ull << bits) - 1;
            }
        }
    }
    if (!vk.physical) {
        return SDL_SetError("no Vulkan device that can draw to the window");
    }
    return true;
}

static bool create_device(Renderer& renderer) {
    VulkanState& vk = *renderer.vk;
    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(vk.physical, &properties);
    const VkPhysicalDeviceLimits& limits = properties.limits;
    vk.sample_counts = limits.framebufferColorSampleCounts & limits.framebufferDepthSampleCounts;
    vk.timestamp_period = limits.timestampPeriod;
    vk.max_lod_bias = limits.maxSamplerLodBias;
    vkGetPhysicalDeviceMemoryProperties(vk.physical, &vk.memory_properties);

    // its name, for bug reports
    renderer.device = properties.deviceName;
    if (properties.apiVersion >= VK_API_VERSION_1_2) {
        VkPhysicalDeviceDriverProperties driver{
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
        VkPhysicalDeviceProperties2 more{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
        more.pNext = &driver;
        vkGetPhysicalDeviceProperties2(vk.physical, &more);
        renderer.device += std::string(", ") + driver.driverName + " " + driver.driverInfo;
    } else {
        renderer.device += ", driver " + std::to_string(properties.driverVersion);
    }
    SDL_Log("render: %s", renderer.device.c_str());

    VkPhysicalDeviceFeatures supported{};
    vkGetPhysicalDeviceFeatures(vk.physical, &supported);
    VkPhysicalDeviceFeatures features{};
    if (supported.samplerAnisotropy) {
        features.samplerAnisotropy = VK_TRUE;
        vk.max_anisotropy = limits.maxSamplerAnisotropy;
    }
    const float priority = 1;
    VkDeviceQueueCreateInfo queue{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    queue.queueFamilyIndex = vk.family;
    queue.queueCount = 1;
    queue.pQueuePriorities = &priority;
    std::vector<const char*> extensions{VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    PresentWaitFeatures present_wait;
    VkDeviceCreateInfo device{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    device.pNext = vk_present_wait_offer(vk, present_wait, extensions);
    device.queueCreateInfoCount = 1;
    device.pQueueCreateInfos = &queue;
    device.enabledExtensionCount = static_cast<std::uint32_t>(extensions.size());
    device.ppEnabledExtensionNames = extensions.data();
    device.pEnabledFeatures = &features;
    if (!vk_check(vkCreateDevice(vk.physical, &device, nullptr, &vk.device), "create device")) {
        return false;
    }
    vkGetDeviceQueue(vk.device, vk.family, 0, &vk.queue);
    // SDL's offscreen surface (headless measuring) has no present wait behind the call: it would jump to null
    const char* driver = SDL_GetCurrentVideoDriver();
    if (device.pNext && !(driver && std::string_view(driver) == "offscreen")) {
        vk.wait_for_present = reinterpret_cast<PFN_vkWaitForPresentKHR>(
            vkGetDeviceProcAddr(vk.device, "vkWaitForPresentKHR"));
    }
    return true;
}

// one frame's command buffer and its uploads' two, its fence, the acquire's semaphore and the GPU's clock
static bool create_frame(VulkanState& vk) {
    VkCommandPoolCreateInfo pool{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pool.queueFamilyIndex = vk.family;
    pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    if (!vk_check(vkCreateCommandPool(vk.device, &pool, nullptr, &vk.pool), "command pool")) {
        return false;
    }
    if (vk.timestamp_mask) {
        VkQueryPoolCreateInfo queries{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
        queries.queryType = VK_QUERY_TYPE_TIMESTAMP;
        queries.queryCount = 2;
        vkCreateQueryPool(vk.device, &queries, nullptr, &vk.timestamps);
    }
    VkQueryPoolCreateInfo probes{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
    probes.queryType = VK_QUERY_TYPE_OCCLUSION;
    probes.queryCount = max_probes;
    if (!vk_check(vkCreateQueryPool(vk.device, &probes, nullptr, &vk.probes), "probe queries")) {
        return false;
    }
    VkCommandBufferAllocateInfo command{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    command.commandPool = vk.pool;
    command.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    command.commandBufferCount = 1;
    VkFenceCreateInfo fence{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    fence.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    VkSemaphoreCreateInfo semaphore{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VkCommandBufferAllocateInfo uploads = command;
    uploads.commandBufferCount = 2;
    return vk_check(vkAllocateCommandBuffers(vk.device, &command, &vk.command), "command buffer") &&
           vk_check(vkAllocateCommandBuffers(vk.device, &uploads, vk.upload_commands), "upload buffers") &&
           vk_check(vkCreateFence(vk.device, &fence, nullptr, &vk.fence), "fence") &&
           vk_check(vkCreateSemaphore(vk.device, &semaphore, nullptr, &vk.acquired), "semaphore");
}

bool renderer_init(Renderer& renderer, SDL_Window* window, std::string& error) {
    renderer.vk = new VulkanState;
    VulkanState& vk = *renderer.vk;
    vk.window = window;
    vk.options = renderer.options;
    const bool ok = create_instance(vk) &&
                    SDL_Vulkan_CreateSurface(window, vk.instance, nullptr, &vk.surface) &&
                    pick_device(vk) && create_device(renderer) && create_frame(vk) &&
                    vk_create_shading(vk) && vk_fit_window(vk);
    if (!ok) {
        error = SDL_GetError();
        return false;
    }
    // the picture of what has none
    Texture white;
    white.width = white.height = 1;
    white.rgba = {255, 255, 255, 255};
    vk.white = renderer_upload_texture(renderer, white);
    renderer.width = static_cast<int>(vk.picture.extent.width);
    renderer.height = static_cast<int>(vk.picture.extent.height);
    return true;
}

void renderer_shutdown(Renderer& renderer) {
    if (!renderer.vk) {
        return;
    }
    VulkanState& vk = *renderer.vk;
    if (vk.device) {
        if (vk.uploads) {
            vk_end_uploads(vk); // never run
        }
        vkDeviceWaitIdle(vk.device);
        for (GpuModelSet& set : vk.sets) {
            vk_destroy_buffer(vk, set.vertices);
            vk_destroy_buffer(vk, set.indices);
        }
        for (GpuImage& texture : vk.textures) {
            vk_destroy_image(vk, texture);
        }
        vk_release_freed(vk);
        vk_freed_submitted(vk);
        vk_release_freed(vk);
        vk_uploads_done(vk);
        vk_destroy_buffer(vk, vk.staging);
        vk_destroy_targets(vk);
        vk_destroy_shading(vk);
        vkDestroySwapchainKHR(vk.device, vk.swapchain, nullptr);
        vkDestroySemaphore(vk.device, vk.acquired, nullptr);
        for (VkSemaphore finished : vk.finished) {
            vkDestroySemaphore(vk.device, finished, nullptr);
        }
        vkDestroyQueryPool(vk.device, vk.timestamps, nullptr);
        vkDestroyQueryPool(vk.device, vk.probes, nullptr);
        vkDestroyFence(vk.device, vk.fence, nullptr);
        vkDestroyCommandPool(vk.device, vk.pool, nullptr);
        vk_free_memory(vk);
        vkDestroyDevice(vk.device, nullptr);
    }
    if (vk.instance) {
        vkDestroySurfaceKHR(vk.instance, vk.surface, nullptr);
        vkDestroyInstance(vk.instance, nullptr);
    }
    delete renderer.vk;
    renderer.vk = nullptr;
}
