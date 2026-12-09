// The 2D, over the finished 3D at the window's own resolution.
#include "render/sprite_frame.hpp"
#include "render/vk_internal.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

static constexpr std::uint32_t vertices_per_sprite = 6;

static void sprite_vertices(const Sprite& sprite, float window_width, float window_height, float hud_width,
                            SpriteVertex out[vertices_per_sprite]) {
    const float rect_width = sprite.rect[2] * window_width;
    const float rect_height = sprite.rect[3] * window_height;
    const SpriteFrame frame = sprite_frame(static_cast<int>(rect_width), static_cast<int>(rect_height));
    const float moved = anchor_shift(sprite.anchor, frame.spread, hud_width);
    const float turn = sprite.turn * 3.14159265f / 180;
    const float c = std::cos(turn), s = std::sin(turn);
    const float half_width = sprite.width / 2, half_height = sprite.height / 2;
    const float middle_x = sprite.x + half_width, middle_y = sprite.y + half_height;
    const int corners[vertices_per_sprite][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
    for (std::uint32_t i = 0; i < vertices_per_sprite; ++i) {
        // where the corner is on the 640x480 screen
        const float dx = corners[i][0] ? half_width : -half_width;
        const float dy = corners[i][1] ? half_height : -half_height;
        const int corner = corners[i][1] * 2 + corners[i][0];
        const float x = middle_x + dx * c - dy * s + sprite.shift[corner * 2];
        const float y = middle_y + dx * s + dy * c + sprite.shift[corner * 2 + 1];
        // and in the window, -1..1
        float px = x / 640, py = y / 480;
        if (!sprite.stretch) {
            px = (frame.x + (x + moved) * frame.scale) / rect_width;
            py = (frame.y + (y + sprite.anchor_y * frame.spread_y) * frame.scale) / rect_height;
        }
        px = sprite.rect[0] + px * sprite.rect[2];
        py = sprite.rect[1] + py * sprite.rect[3];
        const Colour& colour = sprite.colour;
        const Colour& add = sprite.add;
        out[i] = {{px * 2 - 1, py * 2 - 1},
                  {sprite.uv[corners[i][0] ? 2 : 0], sprite.uv[corners[i][1] ? 3 : 1]},
                  {colour.r, colour.g, colour.b, colour.a},
                  {add.r, add.g, add.b, add.a}};
    }
}

bool vk_prepare_sprites(VulkanState& vk, const Frame& frame) {
    std::vector<SpriteVertex> vertices(frame.sprites.size() * vertices_per_sprite);
    for (std::size_t i = 0; i < frame.sprites.size(); ++i) {
        sprite_vertices(frame.sprites[i], static_cast<float>(vk.output.width),
                        static_cast<float>(vk.output.height), frame.hud_width, &vertices[i * vertices_per_sprite]);
    }
    return vk_fill_buffer(vk, vertices.data(), vertices.size() * sizeof(SpriteVertex),
                          VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, vk.sprites);
}

void vk_record_sprites(VulkanState& vk, const Frame& frame) {
    const VkViewport viewport{
        0, 0, static_cast<float>(vk.output.width), static_cast<float>(vk.output.height), 0, 1};
    const VkRect2D area{{0, 0}, vk.picture.extent};
    const VkDeviceSize zero = 0;
    vkCmdSetViewport(vk.command, 0, 1, &viewport);
    vkCmdSetScissor(vk.command, 0, 1, &area);
    vkCmdBindVertexBuffers(vk.command, 0, 1, &vk.sprites.buffer, &zero);
    const SamplerKey clamped = {Wrap::clamp, Wrap::clamp, false, true, 0};
    const SamplerKey samplers[pictures_in_set] = {clamped, clamped, clamped, clamped, clamped};
    std::uint32_t first = 0;
    while (first < frame.sprites.size()) {
        // the run of sprites that look the same
        const Sprite& sprite = frame.sprites[first];
        std::uint32_t last = first + 1;
        while (last < frame.sprites.size() && frame.sprites[last].texture == sprite.texture &&
               frame.sprites[last].blend == sprite.blend &&
               std::equal(std::begin(sprite.rect), std::end(sprite.rect), std::begin(frame.sprites[last].rect))) {
            last += 1;
        }
        // kept inside its own view
        const float width = static_cast<float>(vk.output.width), height = static_cast<float>(vk.output.height);
        const auto x0 = static_cast<std::int32_t>(std::max(sprite.rect[0] * width, 0.0f));
        const auto y0 = static_cast<std::int32_t>(std::max(sprite.rect[1] * height, 0.0f));
        const auto x1 = static_cast<std::int32_t>(std::min((sprite.rect[0] + sprite.rect[2]) * width,
                                                           static_cast<float>(area.extent.width)));
        const auto y1 = static_cast<std::int32_t>(std::min((sprite.rect[1] + sprite.rect[3]) * height,
                                                           static_cast<float>(area.extent.height)));
        const VkRect2D view{{x0, y0},
                            {static_cast<std::uint32_t>(std::max(x1 - x0, 0)),
                             static_cast<std::uint32_t>(std::max(y1 - y0, 0))}};
        vkCmdSetScissor(vk.command, 0, 1, &view);
        const TextureId textures[pictures_in_set] = {sprite.texture, vk.white, vk.white, vk.white,
                                                     vk.white, vk.white};
        const VkDescriptorSet set = vk_texture_set(vk, textures, samplers);
        const VkPipeline pipeline = vk_sprite_pipeline(vk, sprite.blend);
        if (set && pipeline) {
            vkCmdBindPipeline(vk.command, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
            vkCmdBindDescriptorSets(vk.command, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.pipeline_layout,
                                    1, 1, &set, 0, nullptr);
            vkCmdDraw(vk.command, (last - first) * vertices_per_sprite, 1,
                      first * vertices_per_sprite, 0);
        }
        first = last;
    }
}
