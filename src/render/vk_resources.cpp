// Models and pictures to the GPU and back off it.
#include "render/vk_internal.hpp"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cstring>

void vk_release_freed(VulkanState& vk) {
    for (GpuBuffer& buffer : vk.freed_buffers_submitted) {
        vk_destroy_buffer(vk, buffer);
    }
    vk.freed_buffers_submitted.clear();
    for (GpuImage& image : vk.freed_images_submitted) {
        vk_destroy_image(vk, image);
    }
    vk.freed_images_submitted.clear();
    vk_forget_sets(vk, vk.freed_textures);
    vk.freed_textures.clear();
}

void vk_freed_submitted(VulkanState& vk) {
    vk.freed_buffers_submitted.insert(vk.freed_buffers_submitted.end(), vk.freed_buffers.begin(),
                                      vk.freed_buffers.end());
    vk.freed_buffers.clear();
    vk.freed_images_submitted.insert(vk.freed_images_submitted.end(), vk.freed_images.begin(),
                                     vk.freed_images.end());
    vk.freed_images.clear();
}

static bool upload_buffer(VulkanState& vk, const void* data, VkDeviceSize size,
                          VkBufferUsageFlags usage, GpuBuffer& out) {
    VkBuffer staging = VK_NULL_HANDLE;
    VkDeviceSize offset = 0;
    if (!vk_create_buffer(vk, size, usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                          VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, out) ||
        !vk_stage(vk, data, size, staging, offset)) {
        return false;
    }
    const VkBufferCopy copy{offset, 0, size};
    vkCmdCopyBuffer(vk.uploads, staging, out.buffer, 1, &copy);
    return true;
}

TextureId renderer_upload_texture(Renderer& renderer, const Texture& texture) {
    VulkanState& vk = *renderer.vk;
    // each mip level's place in the pixels, as many as are really there
    std::vector<VkBufferImageCopy> copies;
    VkDeviceSize at = 0;
    for (int level = 0; level < std::max(texture.levels, 1); ++level) {
        const auto width = static_cast<std::uint32_t>(std::max(texture.width >> level, 1));
        const auto height = static_cast<std::uint32_t>(std::max(texture.height >> level, 1));
        const VkDeviceSize size = static_cast<VkDeviceSize>(width) * height * 4;
        if (at + size > texture.rgba.size()) {
            break;
        }
        VkBufferImageCopy copy{};
        copy.bufferOffset = at;
        copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, static_cast<std::uint32_t>(level), 0,
                                 1};
        copy.imageExtent = {width, height, 1};
        copies.push_back(copy);
        at += size;
    }
    if (texture.width <= 0 || texture.height <= 0 || copies.empty()) {
        return no_texture;
    }

    GpuImage image;
    VkBuffer staging = VK_NULL_HANDLE;
    VkDeviceSize offset = 0;
    const int levels = static_cast<int>(copies.size());
    if (!vk_create_image(vk, texture.width, texture.height, levels, VK_SAMPLE_COUNT_1_BIT,
                         VK_FORMAT_R8G8B8A8_UNORM,
                         VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, image) ||
        !vk_stage(vk, texture.rgba.data(), at, staging, offset)) {
        vk_destroy_image(vk, image);
        return no_texture;
    }
    for (VkBufferImageCopy& copy : copies) {
        copy.bufferOffset += offset;
    }
    vk_barrier(vk.uploads, image.image, VK_IMAGE_LAYOUT_UNDEFINED,
               VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, levels);
    vkCmdCopyBufferToImage(vk.uploads, staging, image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                           static_cast<std::uint32_t>(levels), copies.data());
    vk_barrier(vk.uploads, image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
               VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, levels);

    // a freed place, else a new one
    for (std::size_t i = 0; i < vk.textures.size(); ++i) {
        if (!vk.textures[i].image) {
            vk.textures[i] = image;
            return static_cast<TextureId>(i);
        }
    }
    vk.textures.push_back(image);
    return static_cast<TextureId>(vk.textures.size()) - 1;
}

void renderer_free_texture(Renderer& renderer, TextureId texture) {
    VulkanState& vk = *renderer.vk;
    if (texture < 0 || texture >= static_cast<int>(vk.textures.size()) || texture == vk.white ||
        !vk.textures[texture].image) {
        return;
    }
    vk.freed_images.push_back(vk.textures[texture]);
    vk.freed_textures.push_back(texture);
    vk.textures[texture] = {};
}

ModelId renderer_upload_models(Renderer& renderer, const ModelSet& models) {
    VulkanState& vk = *renderer.vk;
    GpuModelSet set;
    set.first = static_cast<ModelId>(vk.models.size());
    set.count = static_cast<int>(models.models.size());
    for (const Texture& texture : models.textures) {
        set.textures.push_back(renderer_upload_texture(renderer, texture));
    }

    // every model's vertices and indices one after the other
    std::vector<ModelVertex> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<GpuModel> added;
    for (const Model& model : models.models) {
        GpuModel gpu;
        gpu.set = static_cast<int>(vk.sets.size());
        gpu.first_vertex = static_cast<std::int32_t>(vertices.size());
        gpu.centre = model.centre;
        gpu.radius = model.radius;
        gpu.shapes = model.shapes;
        for (ModelShape& shape : gpu.shapes) {
            shape.first_index += static_cast<std::uint32_t>(indices.size());
            for (ModelLayer& layer : shape.layers) {
                const bool there =
                    layer.texture >= 0 && layer.texture < static_cast<int>(set.textures.size());
                layer.texture = there ? set.textures[layer.texture] : no_texture;
            }
            // its pipeline now, not in the first frame that shows it
            vk_model_pipeline(vk, vk_shape_key(shape, ModelDraw{}));
        }
        vertices.insert(vertices.end(), model.vertices.begin(), model.vertices.end());
        indices.insert(indices.end(), model.indices.begin(), model.indices.end());
        added.push_back(gpu);
    }
    const bool ok = vertices.empty() || indices.empty() ||
                    (upload_buffer(vk, vertices.data(), vertices.size() * sizeof(ModelVertex),
                                   VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, set.vertices) &&
                     upload_buffer(vk, indices.data(), indices.size() * 4,
                                   VK_BUFFER_USAGE_INDEX_BUFFER_BIT, set.indices));
    vk.models.insert(vk.models.end(), added.begin(), added.end());
    vk.sets.push_back(set);
    if (!ok) {
        renderer_free_models(renderer, set.first);
        return -1;
    }
    return set.first;
}

TextureId renderer_model_texture(const Renderer& renderer, ModelId model, int layer) {
    const VulkanState& vk = *renderer.vk;
    if (model < 0 || model >= static_cast<int>(vk.models.size()) ||
        vk.models[model].shapes.empty() || layer < 0 || layer >= vk.models[model].shapes[0].layer_count) {
        return no_texture;
    }
    return vk.models[model].shapes[0].layers[layer].texture;
}

void renderer_free_models(Renderer& renderer, ModelId first) {
    VulkanState& vk = *renderer.vk;
    for (GpuModelSet& set : vk.sets) {
        if (first < 0 || set.first != first) {
            continue;
        }
        for (int i = 0; i < set.count; ++i) {
            vk.models[first + i] = {};
        }
        for (TextureId texture : set.textures) {
            renderer_free_texture(renderer, texture);
        }
        vk.freed_buffers.push_back(set.vertices);
        vk.freed_buffers.push_back(set.indices);
        set = {};
        break;
    }
    // the ids at the end are used again
    while (!vk.models.empty() && vk.models.back().set < 0) {
        vk.models.pop_back();
    }
    while (!vk.sets.empty() && vk.sets.back().first < 0) {
        vk.sets.pop_back();
    }
}
