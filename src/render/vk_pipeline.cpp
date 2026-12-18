// The shaders, the pipelines made from them, and the pictures they read.
#include "render/vk_internal.hpp"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cstddef>

// assets/shaders, compiled (cmake/renderer.cmake)
#include "model.frag.spv.h"
#include "model.vert.spv.h"
#include "quad.frag.spv.h"
#include "quad_samples.frag.spv.h"
#include "quad.vert.spv.h"
#include "sprite.frag.spv.h"
#include "sprite.vert.spv.h"

static constexpr std::uint32_t max_texture_sets = 8192;

static bool make_shader(VulkanState& vk, const std::uint32_t* code, std::size_t bytes,
                        VkShaderModule& out) {
    VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    info.codeSize = bytes;
    info.pCode = code;
    return vk_check(vkCreateShaderModule(vk.device, &info, nullptr, &out), "shader");
}

bool vk_create_shading(VulkanState& vk) {
    if (!make_shader(vk, model_vert_spv, sizeof model_vert_spv, vk.model_vert) ||
        !make_shader(vk, model_frag_spv, sizeof model_frag_spv, vk.model_frag) ||
        !make_shader(vk, sprite_vert_spv, sizeof sprite_vert_spv, vk.sprite_vert) ||
        !make_shader(vk, sprite_frag_spv, sizeof sprite_frag_spv, vk.sprite_frag) ||
        !make_shader(vk, quad_vert_spv, sizeof quad_vert_spv, vk.quad_vert) ||
        !make_shader(vk, quad_frag_spv, sizeof quad_frag_spv, vk.quad_frag) ||
        !make_shader(vk, quad_samples_frag_spv, sizeof quad_samples_frag_spv, vk.quad_frag_samples)) {
        return false;
    }

    // set 0: scenes, draws, bones and the reflections; set 1: pictures
    const VkShaderStageFlags both = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    VkDescriptorSetLayoutBinding frame[5], textures[pictures_in_set];
    for (std::uint32_t i = 0; i < 3; ++i) {
        frame[i] = {i, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, both, nullptr};
    }
    frame[3] = {3, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT,
                nullptr};
    // the made pictures, for the shadows that are pictures
    frame[4] = {4, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, max_made_pictures,
                VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
    for (std::uint32_t i = 0; i < pictures_in_set; ++i) {
        textures[i] = {i, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1,
                       VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
    }
    VkDescriptorSetLayoutCreateInfo layout{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    layout.bindingCount = 5;
    layout.pBindings = frame;
    if (!vk_check(vkCreateDescriptorSetLayout(vk.device, &layout, nullptr, &vk.frame_layout),
                  "frame layout")) {
        return false;
    }
    layout.bindingCount = pictures_in_set;
    layout.pBindings = textures;
    if (!vk_check(vkCreateDescriptorSetLayout(vk.device, &layout, nullptr, &vk.texture_layout),
                  "texture layout")) {
        return false;
    }
    const VkDescriptorSetLayout layouts[2] = {vk.frame_layout, vk.texture_layout};
    const VkPushConstantRange push{both, 0, sizeof(ShapeConstants)};
    VkPipelineLayoutCreateInfo pipeline{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pipeline.setLayoutCount = 2;
    pipeline.pSetLayouts = layouts;
    pipeline.pushConstantRangeCount = 1;
    pipeline.pPushConstantRanges = &push;
    if (!vk_check(vkCreatePipelineLayout(vk.device, &pipeline, nullptr, &vk.pipeline_layout),
                  "pipeline layout")) {
        return false;
    }

    // the sets
    const VkDescriptorPoolSize frame_sizes[2] = {{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 6},
                                                 {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 2 * (1 + max_made_pictures)}};
    const VkDescriptorPoolSize pictures{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                                        pictures_in_set * max_texture_sets};
    VkDescriptorPoolCreateInfo pool{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    pool.maxSets = 2;
    pool.poolSizeCount = 2;
    pool.pPoolSizes = frame_sizes;
    if (!vk_check(vkCreateDescriptorPool(vk.device, &pool, nullptr, &vk.frame_pool), "pool")) {
        return false;
    }
    pool.maxSets = max_texture_sets;
    pool.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT; // a freed texture's sets alone
    pool.poolSizeCount = 1;
    pool.pPoolSizes = &pictures;
    if (!vk_check(vkCreateDescriptorPool(vk.device, &pool, nullptr, &vk.texture_pool), "pool")) {
        return false;
    }
    VkDescriptorSetAllocateInfo allocate{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    allocate.descriptorPool = vk.frame_pool;
    allocate.descriptorSetCount = 1;
    allocate.pSetLayouts = &vk.frame_layout;
    return vk_check(vkAllocateDescriptorSets(vk.device, &allocate, &vk.frame_set), "frame set") &&
           vk_check(vkAllocateDescriptorSets(vk.device, &allocate, &vk.mirror_set), "mirror set");
}

void vk_destroy_pipelines(VulkanState& vk) {
    for (auto& [key, pipeline] : vk.pipelines) {
        vkDestroyPipeline(vk.device, pipeline, nullptr);
    }
    vk.pipelines.clear();
    for (VkPipeline& pipeline : vk.sprite_pipelines) {
        vkDestroyPipeline(vk.device, pipeline, nullptr);
        pipeline = VK_NULL_HANDLE;
    }
    for (VkPipeline& pipeline : vk.quad_pipelines) {
        vkDestroyPipeline(vk.device, pipeline, nullptr);
        pipeline = VK_NULL_HANDLE;
    }
    for (VkPipeline& pipeline : vk.mask_pipelines) {
        vkDestroyPipeline(vk.device, pipeline, nullptr);
        pipeline = VK_NULL_HANDLE;
    }
}

void vk_destroy_shading(VulkanState& vk) {
    vk_destroy_pipelines(vk);
    vk_forget_textures(vk);
    for (GpuBuffer* buffer : {&vk.scenes, &vk.draws, &vk.bones, &vk.sprites, &vk.quads}) {
        vk_destroy_buffer(vk, *buffer);
    }
    for (VkShaderModule shader : {vk.model_vert, vk.model_frag, vk.sprite_vert, vk.sprite_frag, vk.quad_vert, vk.quad_frag,
                                  vk.quad_frag_samples}) {
        vkDestroyShaderModule(vk.device, shader, nullptr);
    }
    vkDestroyDescriptorPool(vk.device, vk.frame_pool, nullptr);
    vkDestroyDescriptorPool(vk.device, vk.texture_pool, nullptr);
    vkDestroyPipelineLayout(vk.device, vk.pipeline_layout, nullptr);
    vkDestroyDescriptorSetLayout(vk.device, vk.frame_layout, nullptr);
    vkDestroyDescriptorSetLayout(vk.device, vk.texture_layout, nullptr);
}

static VkSamplerAddressMode address_mode(Wrap wrap) {
    switch (wrap) {
    case Wrap::clamp:
        return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    case Wrap::repeat:
        return VK_SAMPLER_ADDRESS_MODE_REPEAT;
    case Wrap::mirror:
        return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
    }
    return VK_SAMPLER_ADDRESS_MODE_REPEAT;
}

// the files hold the bias in tenths, as a signed byte
static std::uint32_t sampler_bits(const SamplerKey& key) {
    const int bias = std::clamp(static_cast<int>(key.lod_bias * 10), -128, 127) + 128;
    return static_cast<std::uint32_t>(key.u) | static_cast<std::uint32_t>(key.v) << 2 |
           static_cast<std::uint32_t>(key.nearest) << 4 |
           static_cast<std::uint32_t>(key.mips) << 5 | static_cast<std::uint32_t>(bias) << 8;
}

static VkSampler sampler_for(VulkanState& vk, const SamplerKey& key) {
    VkSampler& sampler = vk.samplers[sampler_bits(key)];
    if (sampler) {
        return sampler;
    }
    VkSamplerCreateInfo info{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    info.magFilter = info.minFilter = key.nearest ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
    info.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    info.addressModeU = address_mode(key.u);
    info.addressModeV = address_mode(key.v);
    info.mipLodBias = std::clamp(key.lod_bias, -vk.max_lod_bias, vk.max_lod_bias);
    info.maxLod = key.mips ? VK_LOD_CLAMP_NONE : 0;
    if (!key.nearest && vk.options.anisotropy > 1 && vk.max_anisotropy > 1) {
        info.anisotropyEnable = VK_TRUE;
        info.maxAnisotropy = std::min(static_cast<float>(vk.options.anisotropy), vk.max_anisotropy);
    }
    vk_check(vkCreateSampler(vk.device, &info, nullptr, &sampler), "sampler");
    return sampler;
}

void vk_write_frame_set(VulkanState& vk) {
    const VkDescriptorBufferInfo buffers[3] = {{vk.scenes.buffer, 0, VK_WHOLE_SIZE},
                                               {vk.draws.buffer, 0, VK_WHOLE_SIZE},
                                               {vk.bones.buffer, 0, VK_WHOLE_SIZE}};
    const SamplerKey smooth = {Wrap::clamp, Wrap::clamp, false, false, 0};
    // a reflection can't show itself
    const VkDescriptorImageInfo mirrors[2] = {
        {sampler_for(vk, smooth), vk.mirror.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
        {sampler_for(vk, smooth), vk.textures[vk.white].view,
         VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
    // the made pictures; none for what is drawn before them or into them
    VkDescriptorImageInfo made[max_made_pictures], none[max_made_pictures];
    for (int i = 0; i < max_made_pictures; ++i) {
        none[i] = mirrors[1];
        made[i] = mirrors[1];
        if (vk.made[i].view) {
            made[i].imageView = vk.made[i].view;
        }
    }
    VkWriteDescriptorSet writes[3]{};
    writes[0].sType = writes[1].sType = writes[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    writes[0].descriptorCount = 3;
    writes[0].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    writes[0].pBufferInfo = buffers;
    writes[1].dstBinding = 3;
    writes[1].descriptorCount = 1;
    writes[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    writes[2].dstBinding = 4;
    writes[2].descriptorCount = max_made_pictures;
    writes[2].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    writes[0].dstSet = writes[1].dstSet = writes[2].dstSet = vk.frame_set;
    writes[1].pImageInfo = &mirrors[0];
    writes[2].pImageInfo = made;
    vkUpdateDescriptorSets(vk.device, 3, writes, 0, nullptr);
    writes[0].dstSet = writes[1].dstSet = writes[2].dstSet = vk.mirror_set;
    writes[1].pImageInfo = &mirrors[1];
    writes[2].pImageInfo = none;
    vkUpdateDescriptorSets(vk.device, 3, writes, 0, nullptr);
}

// GX's blend factors. What a frame holds has no alpha on the GameCube: it reads as 1
static VkBlendFactor blend_factor(Factor factor, bool is_source) {
    switch (factor) {
    case Factor::zero:
        return VK_BLEND_FACTOR_ZERO;
    case Factor::one:
        return VK_BLEND_FACTOR_ONE;
    case Factor::src_colour: // of the other side: GX_BL_DSTCLR is the same number
        return is_source ? VK_BLEND_FACTOR_DST_COLOR : VK_BLEND_FACTOR_SRC_COLOR;
    case Factor::inv_src_colour:
        return is_source ? VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR
                         : VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR;
    case Factor::src_alpha:
        return VK_BLEND_FACTOR_SRC_ALPHA;
    case Factor::inv_src_alpha:
        return VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    case Factor::dst_alpha:
        return VK_BLEND_FACTOR_ONE;
    case Factor::inv_dst_alpha:
        return VK_BLEND_FACTOR_ZERO;
    }
    return VK_BLEND_FACTOR_ONE;
}

// everything the model and sprite pipelines have in common
static VkPipeline make_pipeline(VulkanState& vk, VkShaderModule vert, VkShaderModule frag,
                                const VkPipelineVertexInputStateCreateInfo& input,
                                VkRenderPass pass, VkSampleCountFlagBits samples,
                                const PipelineKey& key) {
    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0].sType = stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vert;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = frag;
    stages[0].pName = stages[1].pName = "main";
    VkPipelineInputAssemblyStateCreateInfo assembly{
        VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo viewport{
        VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewport.viewportCount = viewport.scissorCount = 1;
    // a front face turns counter-clockwise on the screen
    VkPipelineRasterizationStateCreateInfo raster{
        VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.cullMode = key.cull == Cull::back    ? VK_CULL_MODE_BACK_BIT
                      : key.cull == Cull::front ? VK_CULL_MODE_FRONT_BIT
                                                : VK_CULL_MODE_NONE;
    raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    raster.lineWidth = 1;
    VkPipelineMultisampleStateCreateInfo multisample{
        VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    multisample.rasterizationSamples = samples;
    // GX_LEQUAL, with near at 1. GX writes no depth when it tests none, and neither does Vulkan
    VkPipelineDepthStencilStateCreateInfo depth{
        VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    depth.depthTestEnable = key.depth_test || key.depth_always;
    depth.depthWriteEnable = key.depth_write;
    depth.depthCompareOp = key.depth_always   ? VK_COMPARE_OP_ALWAYS
                           : key.depth_behind ? VK_COMPARE_OP_LESS_OR_EQUAL
                                              : VK_COMPARE_OP_GREATER_OR_EQUAL;
    VkPipelineColorBlendAttachmentState blend{};
    blend.blendEnable = VK_TRUE;
    blend.srcColorBlendFactor = blend_factor(key.src, true);
    blend.dstColorBlendFactor = blend_factor(key.dst, false);
    blend.colorWriteMask =
        VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT;
    VkPipelineColorBlendStateCreateInfo blending{
        VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blending.attachmentCount = 1;
    blending.pAttachments = &blend;
    const VkDynamicState dynamic_states[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamic.dynamicStateCount = 2;
    dynamic.pDynamicStates = dynamic_states;

    VkGraphicsPipelineCreateInfo create{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    create.stageCount = 2;
    create.pStages = stages;
    create.pVertexInputState = &input;
    create.pInputAssemblyState = &assembly;
    create.pViewportState = &viewport;
    create.pRasterizationState = &raster;
    create.pMultisampleState = &multisample;
    create.pDepthStencilState = &depth;
    create.pColorBlendState = &blending;
    create.pDynamicState = &dynamic;
    create.layout = vk.pipeline_layout;
    create.renderPass = pass;
    VkPipeline pipeline = VK_NULL_HANDLE;
    vk_check(vkCreateGraphicsPipelines(vk.device, VK_NULL_HANDLE, 1, &create, nullptr, &pipeline),
             "pipeline");
    return pipeline;
}

PipelineKey vk_shape_key(const ModelShape& shape, const ModelDraw& draw, bool mirrored) {
    PipelineKey key;
    key.src = shape.src;
    key.dst = shape.dst;
    key.cull = shape.cull;
    if (mirrored && key.cull != Cull::none) {
        key.cull = key.cull == Cull::back ? Cull::front : Cull::back;
    }
    key.depth_test = draw.depth_test;
    key.depth_write = draw.depth_write;
    key.depth_behind = draw.depth_behind;
    key.depth_always = draw.depth_always;
    // decomp: nlObjPutTrnsl (a Naomi model's opaque shapes blend once it is faded)
    if (draw.sort != Sort::translucent && shape.src == Factor::one && shape.dst == Factor::zero) {
        key.src = Factor::src_alpha;
        key.dst = Factor::inv_src_alpha;
    }
    if (draw.blends) {
        key.src = Factor::src_alpha;
        key.dst = Factor::inv_src_alpha;
    }
    if (draw.adds) {
        key.src = Factor::one;
        key.dst = Factor::one;
    }
    return key;
}

// the mirrors' pass draws one sample a pixel; with many in the scenes' it needs pipelines of its own
static bool one_sample(const VulkanState& vk) {
    return vk.one_sample && vk.samples != VK_SAMPLE_COUNT_1_BIT;
}

static VkRenderPass pass_now(const VulkanState& vk) {
    return one_sample(vk) ? vk.mirror_pass : vk.scene_pass;
}

static VkSampleCountFlagBits samples_now(const VulkanState& vk) {
    return one_sample(vk) ? VK_SAMPLE_COUNT_1_BIT : vk.samples;
}

VkPipeline vk_model_pipeline(VulkanState& vk, const PipelineKey& key) {
    const std::uint32_t bits = static_cast<std::uint32_t>(key.src) |
                               static_cast<std::uint32_t>(key.dst) << 4 |
                               static_cast<std::uint32_t>(key.cull) << 8 |
                               static_cast<std::uint32_t>(key.depth_test) << 12 |
                               static_cast<std::uint32_t>(key.depth_write) << 13 |
                               static_cast<std::uint32_t>(one_sample(vk)) << 14 |
                               static_cast<std::uint32_t>(key.depth_behind) << 15 |
                               static_cast<std::uint32_t>(key.depth_always) << 16;
    const auto found = vk.pipelines.find(bits);
    if (found != vk.pipelines.end()) {
        return found->second;
    }
    const VkVertexInputBindingDescription binding{0, sizeof(ModelVertex),
                                                  VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription attributes[] = {
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(ModelVertex, position)},
        {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(ModelVertex, normal)},
        {2, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(ModelVertex, colour)},
        {3, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(ModelVertex, uv)},
        {4, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(ModelVertex, uv) + 8},
        {5, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(ModelVertex, uv) + 16},
        {6, 0, VK_FORMAT_R8G8B8A8_UINT, offsetof(ModelVertex, bones)},
        {7, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(ModelVertex, weights)},
    };
    VkPipelineVertexInputStateCreateInfo input{
        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    input.vertexBindingDescriptionCount = 1;
    input.pVertexBindingDescriptions = &binding;
    input.vertexAttributeDescriptionCount = 8;
    input.pVertexAttributeDescriptions = attributes;
    const VkPipeline pipeline = make_pipeline(vk, vk.model_vert, vk.model_frag, input, pass_now(vk),
                                              samples_now(vk), key);
    vk.pipelines[bits] = pipeline;
    return pipeline;
}

void vk_remake_pipelines(VulkanState& vk, std::span<const std::uint32_t> used) {
    for (const std::uint32_t bits : used) {
        PipelineKey key;
        key.src = static_cast<Factor>(bits & 15);
        key.dst = static_cast<Factor>(bits >> 4 & 15);
        key.cull = static_cast<Cull>(bits >> 8 & 15);
        key.depth_test = bits >> 12 & 1;
        key.depth_write = bits >> 13 & 1;
        vk.one_sample = bits >> 14 & 1;
        key.depth_behind = bits >> 15 & 1;
        key.depth_always = bits >> 16 & 1;
        vk_model_pipeline(vk, key);
    }
    vk.one_sample = false;
}

VkPipeline vk_sprite_pipeline(VulkanState& vk, SpriteBlend blend) {
    VkPipeline& pipeline = vk.sprite_pipelines[static_cast<int>(blend)];
    if (pipeline) {
        return pipeline;
    }
    PipelineKey key;
    key.dst = blend == SpriteBlend::add ? Factor::one : Factor::inv_src_alpha;
    key.cull = Cull::none;
    key.depth_test = key.depth_write = false;
    const VkVertexInputBindingDescription binding{0, sizeof(SpriteVertex),
                                                  VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription attributes[] = {
        {0, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(SpriteVertex, position)},
        {1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(SpriteVertex, uv)},
        {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(SpriteVertex, colour)},
        {3, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(SpriteVertex, add)},
    };
    VkPipelineVertexInputStateCreateInfo input{
        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    input.vertexBindingDescriptionCount = 1;
    input.pVertexBindingDescriptions = &binding;
    input.vertexAttributeDescriptionCount = 4;
    input.pVertexAttributeDescriptions = attributes;
    pipeline = make_pipeline(vk, vk.sprite_vert, vk.sprite_frag, input, vk.sprite_pass,
                             VK_SAMPLE_COUNT_1_BIT, key);
    return pipeline;
}

VkPipeline vk_quad_pipeline(VulkanState& vk, SpriteBlend blend, bool depth_test) {
    VkPipeline& pipeline =
        vk.quad_pipelines[static_cast<int>(blend) + (depth_test ? 2 : 0) + (one_sample(vk) ? 4 : 0)];
    if (pipeline) {
        return pipeline;
    }
    PipelineKey key; // GX_BL_ONE, GX_BL_ONE when it adds
    key.src = blend == SpriteBlend::add ? Factor::one : Factor::src_alpha;
    key.dst = blend == SpriteBlend::add ? Factor::one : Factor::inv_src_alpha;
    key.cull = Cull::none;
    key.depth_test = depth_test;
    key.depth_write = false;
    const VkVertexInputBindingDescription binding{0, sizeof(QuadVertex), VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription attributes[] = {
        {0, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(QuadVertex, position)},
        {1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(QuadVertex, uv)},
        {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(QuadVertex, colour)},
        {3, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(QuadVertex, bend_uv)},
        {4, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(QuadVertex, bend_row0)},
        {5, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(QuadVertex, bend_row1)},
    };
    VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    input.vertexBindingDescriptionCount = 1;
    input.pVertexBindingDescriptions = &binding;
    input.vertexAttributeDescriptionCount = 6;
    input.pVertexAttributeDescriptions = attributes;
    const VkShaderModule frag = samples_now(vk) != VK_SAMPLE_COUNT_1_BIT ? vk.quad_frag_samples : vk.quad_frag;
    pipeline = make_pipeline(vk, vk.quad_vert, frag, input, pass_now(vk), samples_now(vk), key);
    return pipeline;
}

VkPipeline vk_mask_pipeline(VulkanState& vk) {
    VkPipeline& pipeline = vk.mask_pipelines[one_sample(vk) ? 1 : 0];
    if (pipeline) {
        return pipeline;
    }
    PipelineKey key; // GX_BL_ZERO, GX_BL_ONE: the colour stays
    key.src = Factor::zero;
    key.dst = Factor::one;
    key.cull = Cull::none;
    key.depth_always = true;
    key.depth_write = true;
    const VkVertexInputBindingDescription binding{0, sizeof(QuadVertex), VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription attributes[] = {
        {0, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(QuadVertex, position)},
        {1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(QuadVertex, uv)},
        {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(QuadVertex, colour)},
        {3, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(QuadVertex, bend_uv)},
        {4, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(QuadVertex, bend_row0)},
        {5, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(QuadVertex, bend_row1)},
    };
    VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    input.vertexBindingDescriptionCount = 1;
    input.pVertexBindingDescriptions = &binding;
    input.vertexAttributeDescriptionCount = 6;
    input.pVertexAttributeDescriptions = attributes;
    const VkShaderModule frag = samples_now(vk) != VK_SAMPLE_COUNT_1_BIT ? vk.quad_frag_samples : vk.quad_frag;
    pipeline = make_pipeline(vk, vk.quad_vert, frag, input, pass_now(vk), samples_now(vk), key);
    return pipeline;
}

VkDescriptorSet vk_texture_set(VulkanState& vk, const TextureId (&textures)[pictures_in_set],
                               const SamplerKey (&samplers)[pictures_in_set]) {
    // the scenes as drawn: one set, written again when the pictures are made anew
    if (textures[0] == scene_picture) {
        if (!vk.scene_picture_set) {
            VkDescriptorSetAllocateInfo allocate{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
            allocate.descriptorPool = vk.texture_pool;
            allocate.descriptorSetCount = 1;
            allocate.pSetLayouts = &vk.texture_layout;
            if (!vk_check(vkAllocateDescriptorSets(vk.device, &allocate, &vk.scene_picture_set), "scene set")) {
                return VK_NULL_HANDLE;
            }
            vk.scene_picture_view = VK_NULL_HANDLE;
        }
        if (vk.scene_picture_view != vk.scene.view) {
            const SamplerKey smooth = {Wrap::clamp, Wrap::clamp, false, false, 0};
            VkDescriptorImageInfo images[pictures_in_set];
            for (int i = 0; i < pictures_in_set; ++i) {
                images[i].sampler = sampler_for(vk, smooth);
                images[i].imageView = i == 0 ? vk.scene.view : vk.textures[vk.white].view;
                images[i].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            }
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstSet = vk.scene_picture_set;
            write.descriptorCount = pictures_in_set;
            write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            write.pImageInfo = images;
            vkUpdateDescriptorSets(vk.device, 1, &write, 0, nullptr);
            vk.scene_picture_view = vk.scene.view;
        }
        return vk.scene_picture_set;
    }
    std::array<std::uint32_t, pictures_in_set * 2> key;
    for (int i = 0; i < pictures_in_set; ++i) {
        key[i * 2] = static_cast<std::uint32_t>(textures[i]);
        key[i * 2 + 1] = sampler_bits(samplers[i]);
    }
    const auto found = vk.texture_sets.find(key);
    if (found != vk.texture_sets.end()) {
        return found->second;
    }
    VkDescriptorSetAllocateInfo allocate{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    allocate.descriptorPool = vk.texture_pool;
    allocate.descriptorSetCount = 1;
    allocate.pSetLayouts = &vk.texture_layout;
    VkDescriptorSet set = VK_NULL_HANDLE;
    if (!vk_check(vkAllocateDescriptorSets(vk.device, &allocate, &set), "texture set")) {
        return VK_NULL_HANDLE;
    }
    VkDescriptorImageInfo images[pictures_in_set];
    for (int i = 0; i < pictures_in_set; ++i) {
        const bool there = textures[i] >= 0 && textures[i] < static_cast<int>(vk.textures.size()) &&
                           vk.textures[textures[i]].view;
        const int made = made_slot(0) - textures[i];
        images[i].sampler = sampler_for(vk, samplers[i]);
        images[i].imageView = vk.textures[there ? textures[i] : vk.white].view;
        if (made >= 0 && made < max_made_pictures && vk.made[made].view) {
            images[i].imageView = vk.made[made].view;
        }
        if (textures[i] == screen_copy && vk.copy.view) {
            images[i].imageView = vk.copy.view;
        }
        if (textures[i] == screen_whole && vk.whole.view) {
            images[i].imageView = vk.whole.view;
        }
        if (textures[i] == screen_depth && vk.depth_copy.view) {
            images[i].imageView = vk.depth_copy.view;
        }
        images[i].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }
    VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    write.dstSet = set;
    write.descriptorCount = pictures_in_set;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = images;
    vkUpdateDescriptorSets(vk.device, 1, &write, 0, nullptr);
    vk.texture_sets[key] = set;
    return set;
}

void vk_forget_sets(VulkanState& vk, std::span<const TextureId> textures) {
    if (textures.empty()) {
        return;
    }
    std::vector<TextureId> sorted(textures.begin(), textures.end());
    std::sort(sorted.begin(), sorted.end());
    std::vector<VkDescriptorSet> sets;
    for (auto it = vk.texture_sets.begin(); it != vk.texture_sets.end();) {
        bool names = false;
        for (int i = 0; i < pictures_in_set && !names; ++i) {
            names = std::binary_search(sorted.begin(), sorted.end(), static_cast<TextureId>(it->first[i * 2]));
        }
        if (!names) {
            ++it;
            continue;
        }
        sets.push_back(it->second);
        it = vk.texture_sets.erase(it);
    }
    if (!sets.empty()) {
        vkFreeDescriptorSets(vk.device, vk.texture_pool, static_cast<std::uint32_t>(sets.size()), sets.data());
    }
}

void vk_forget_textures(VulkanState& vk) {
    vkResetDescriptorPool(vk.device, vk.texture_pool, 0);
    vk.texture_sets.clear();
    vk.scene_picture_set = VK_NULL_HANDLE;
    for (auto& [bits, sampler] : vk.samplers) {
        vkDestroySampler(vk.device, sampler, nullptr);
    }
    vk.samplers.clear();
}
