// Waiting for the display. With v-sync every image presented waits its turn for a refresh, so a
// game faster than its display queues as many frames as the swapchain lets it, and each frame's
// input shows that many refreshes late. Where the device can wait for a present to reach the
// screen (VK_KHR_present_id, VK_KHR_present_wait), each frame waits, before it reads its input,
// until the frame before is on screen: it shows at the next refresh. Two frames go ahead instead
// for a second after a frame took more than 3/4 of a refresh, so a slow frame waits behind one
// already made rather than missing its refresh. Without the extensions the swapchain has the
// fewest images v-sync takes (vk_target.cpp).
#include "render/vk_internal.hpp"

#include <SDL3/SDL.h>
#include <cmath>
#include <cstring>

// a wait that long means the presents aren't reported on screen
static constexpr std::uint64_t wait_timeout_ns = 250'000'000;

static bool has_extension(const std::vector<VkExtensionProperties>& list, const char* name) {
    for (const VkExtensionProperties& extension : list) {
        if (std::strcmp(extension.extensionName, name) == 0) {
            return true;
        }
    }
    return false;
}

const void* vk_present_wait_offer(VulkanState& vk, PresentWaitFeatures& features,
                                  std::vector<const char*>& extensions) {
    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(vk.physical, &properties);
    std::uint32_t count = 0;
    vkEnumerateDeviceExtensionProperties(vk.physical, nullptr, &count, nullptr);
    std::vector<VkExtensionProperties> list(count);
    vkEnumerateDeviceExtensionProperties(vk.physical, nullptr, &count, list.data());
    if (properties.apiVersion < VK_API_VERSION_1_1 ||
        !has_extension(list, VK_KHR_PRESENT_ID_EXTENSION_NAME) ||
        !has_extension(list, VK_KHR_PRESENT_WAIT_EXTENSION_NAME)) {
        return nullptr;
    }
    features.id = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR};
    features.wait = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_FEATURES_KHR};
    features.id.pNext = &features.wait;
    VkPhysicalDeviceFeatures2 supported{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
    supported.pNext = &features.id;
    vkGetPhysicalDeviceFeatures2(vk.physical, &supported);
    if (!features.id.presentId || !features.wait.presentWait) {
        return nullptr;
    }
    extensions.push_back(VK_KHR_PRESENT_ID_EXTENSION_NAME);
    extensions.push_back(VK_KHR_PRESENT_WAIT_EXTENSION_NAME);
    return &features.id;
}

void vk_pacing_swapchain(VulkanState& vk) {
    vk.present_id = vk.shown_id = 0;
    // the display's refresh (60 when SDL can't say, as on Xvfb)
    const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(vk.window));
    vk.refresh_ns = 1e9 / (mode && mode->refresh_rate > 1 ? mode->refresh_rate : 60.0f);
    const char* mode_name = vk.present_mode == VK_PRESENT_MODE_FIFO_KHR      ? "v-sync (FIFO)"
                            : vk.paced                                         ? "mailbox, kept to the refresh"
                            : vk.present_mode == VK_PRESENT_MODE_MAILBOX_KHR ? "mailbox"
                                                                               : "immediate";
    std::uint32_t images = 0;
    vkGetSwapchainImagesKHR(vk.device, vk.swapchain, &images, nullptr);
    SDL_Log("render: %s, %s, %.0f Hz, %u images, %s", SDL_GetCurrentVideoDriver(), mode_name, 1e9 / vk.refresh_ns, images, vk.wait_for_present ? "waits for each frame on screen" : "no present wait");
}

VkResult vk_pacing_present(VulkanState& vk, VkPresentInfoKHR& present) {
    const std::uint64_t next_id = vk.present_id + 1;
    VkPresentIdKHR id{VK_STRUCTURE_TYPE_PRESENT_ID_KHR};
    id.swapchainCount = 1;
    id.pPresentIds = &next_id;
    if (vk.wait_for_present) {
        present.pNext = &id;
    }
    const std::uint64_t wait_start = SDL_GetTicksNS();
    const VkResult result = vkQueuePresentKHR(vk.queue, &present);
    if (vk.wait_for_present && result >= 0) {
        vk.present_id = next_id;
    }
    // a slow frame: two ahead for a second
    const std::uint64_t now = SDL_GetTicksNS();
    vk.waited_ns += static_cast<double>(now - wait_start);
    const double work = static_cast<double>(now - vk.frame_begin) - vk.waited_ns + vk.gpu_ns;
    if (vk.frame_begin && work > vk.refresh_ns * 0.75) {
        vk.two_ahead_until = now + 1'000'000'000;
    }
    return result;
}

void renderer_wait_display(Renderer& renderer) {
    VulkanState& vk = *renderer.vk;
    const std::uint64_t start = SDL_GetTicksNS();
    const std::uint64_t ahead = start < vk.two_ahead_until ? 2 : 1;
    const bool waits = vk.wait_for_present && !vk.swap_stale &&
                       vk.present_mode == VK_PRESENT_MODE_FIFO_KHR && vk.present_id >= ahead;
    if (waits && vk.present_id - (ahead - 1) > vk.shown_id) {
        const std::uint64_t target = vk.present_id - (ahead - 1);
        const VkResult waited =
            vk.wait_for_present(vk.device, vk.swapchain, target, wait_timeout_ns);
        if (waited == VK_SUCCESS || waited == VK_SUBOPTIMAL_KHR) {
            vk.shown_id = target;
        } else if (waited == VK_ERROR_OUT_OF_DATE_KHR) {
            vk.swap_stale = true;
        } else {
            // a present never said on screen (software presentation, or a window that isn't
            // shown): no more waits this run, and the swapchain made again with the fewest images
            SDL_Log("render: a present not said on screen (%d): frames stop waiting for the "
                    "display",
                    static_cast<int>(waited));
            vk.wait_for_present = nullptr;
            vk.swap_stale = true;
        }
    }
    vk.frame_begin = SDL_GetTicksNS();
}

int renderer_paced_rate(const Renderer& renderer) {
    const VulkanState& vk = *renderer.vk;
    return vk.paced ? static_cast<int>(std::lround(1e9 / vk.refresh_ns)) : 0;
}

RendererTimes renderer_times(const Renderer& renderer) {
    const VulkanState& vk = *renderer.vk;
    return {vk.gpu_ns / 1e9, vk.waited_ns / 1e9, SDL_GetTicksNS() < vk.two_ahead_until ? 2 : 1};
}

double renderer_refresh_seconds(const Renderer& renderer) {
    const VulkanState& vk = *renderer.vk;
    return vk.present_mode == VK_PRESENT_MODE_FIFO_KHR || vk.paced ? vk.refresh_ns / 1e9 : 0;
}
