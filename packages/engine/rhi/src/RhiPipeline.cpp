#include <CoreLog.hpp>
#include <RhiGpuReport.hpp>
#include <RhiPipeline.hpp>

#include <array>
#include <chrono>
#include <format>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "VulkanCalls.hpp"
#include "device/DeviceState.hpp"

namespace dwe::rhi {
namespace {

constexpr std::uint32_t SpirvMagic = 0x07230203U;

VkFormat toVulkan(VertexFormat format) {
  switch (format) {
  case VertexFormat::Float1:
    return VK_FORMAT_R32_SFLOAT;
  case VertexFormat::Float2:
    return VK_FORMAT_R32G32_SFLOAT;
  case VertexFormat::Float3:
    return VK_FORMAT_R32G32B32_SFLOAT;
  case VertexFormat::Float4:
    return VK_FORMAT_R32G32B32A32_SFLOAT;
  case VertexFormat::Unorm8x4:
    return VK_FORMAT_R8G8B8A8_UNORM;
  case VertexFormat::Uint8x4:
    return VK_FORMAT_R8G8B8A8_UINT;
  case VertexFormat::Uint16x4:
    return VK_FORMAT_R16G16B16A16_UINT;
  case VertexFormat::Unorm16x4:
    return VK_FORMAT_R16G16B16A16_UNORM;
  case VertexFormat::Uint1:
    return VK_FORMAT_R32_UINT;
  case VertexFormat::Uint2:
    return VK_FORMAT_R32G32_UINT;
  }
  return VK_FORMAT_UNDEFINED;
}

VkPrimitiveTopology toVulkan(Topology topology) {
  switch (topology) {
  case Topology::TriangleList:
    return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
  case Topology::TriangleStrip:
    return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
  case Topology::LineList:
    return VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
  }
  return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
}

VkCullModeFlags toVulkan(CullMode cull) {
  switch (cull) {
  case CullMode::None:
    return VK_CULL_MODE_NONE;
  case CullMode::Front:
    return VK_CULL_MODE_FRONT_BIT;
  case CullMode::Back:
    return VK_CULL_MODE_BACK_BIT;
  }
  return VK_CULL_MODE_NONE;
}

VkCompareOp toVulkan(CompareOp compare) {
  switch (compare) {
  case CompareOp::Never:
    return VK_COMPARE_OP_NEVER;
  case CompareOp::Less:
    return VK_COMPARE_OP_LESS;
  case CompareOp::Equal:
    return VK_COMPARE_OP_EQUAL;
  case CompareOp::LessOrEqual:
    return VK_COMPARE_OP_LESS_OR_EQUAL;
  case CompareOp::Greater:
    return VK_COMPARE_OP_GREATER;
  case CompareOp::NotEqual:
    return VK_COMPARE_OP_NOT_EQUAL;
  case CompareOp::GreaterOrEqual:
    return VK_COMPARE_OP_GREATER_OR_EQUAL;
  case CompareOp::Always:
    return VK_COMPARE_OP_ALWAYS;
  }
  return VK_COMPARE_OP_ALWAYS;
}

VkPipelineColorBlendAttachmentState toVulkan(BlendMode blend) {
  VkPipelineColorBlendAttachmentState state{};
  state.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                         VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
  if (blend == BlendMode::Opaque) {
    return state;
  }
  state.blendEnable = VK_TRUE;
  state.colorBlendOp = VK_BLEND_OP_ADD;
  state.alphaBlendOp = VK_BLEND_OP_ADD;
  state.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
  state.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
  switch (blend) {
  case BlendMode::Opaque:
  case BlendMode::Alpha:
    state.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    state.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    break;
  case BlendMode::PremultipliedAlpha:
    state.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
    state.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    break;
  case BlendMode::Additive:
  case BlendMode::Subtractive:
    state.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    state.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
    state.colorBlendOp =
        blend == BlendMode::Additive ? VK_BLEND_OP_ADD : VK_BLEND_OP_REVERSE_SUBTRACT;
    // The target's alpha stays as it is.
    state.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
    state.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    break;
  case BlendMode::Darken:
  case BlendMode::Screen:
    state.srcColorBlendFactor =
        blend == BlendMode::Screen ? VK_BLEND_FACTOR_ONE : VK_BLEND_FACTOR_ZERO;
    state.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR;
    state.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
    state.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    break;
  }
  return state;
}

} // namespace

core::Result<void> validate(const GraphicsPipelineDesc& desc) {
  const std::string_view name = desc.name;
  if (desc.spirv.size() < 5 || desc.spirv.front() != SpirvMagic) {
    return core::fail(std::format("{}: the shader is not SPIR-V", name));
  }
  if (desc.vertexEntry.empty() || desc.fragmentEntry.empty()) {
    return core::fail(std::format("{}: needs a vertex and a fragment entry point", name));
  }
  if (desc.colorFormat == Format::Undefined || isDepthFormat(desc.colorFormat)) {
    return core::fail(std::format("{}: needs a color target format", name));
  }
  if (desc.depthFormat != Format::Undefined && !isDepthFormat(desc.depthFormat)) {
    return core::fail(std::format("{}: the depth target format holds no depth", name));
  }
  if (desc.depthFormat == Format::Undefined &&
      (desc.depth.test || desc.depth.write || desc.depth.bias)) {
    return core::fail(std::format("{}: depth testing, writing or bias needs a depth target", name));
  }
  if (desc.multisampled != 1 && desc.multisampled != 2 && desc.multisampled != 4 &&
      desc.multisampled != 8) {
    return core::fail(
        std::format("{}: {} samples per pixel is not 1, 2, 4 or 8", name, desc.multisampled));
  }
  if (desc.vertex.stride == 0 && !desc.vertex.attributes.empty()) {
    return core::fail(std::format("{}: vertex attributes need a vertex stride", name));
  }
  std::uint64_t locations = 0;
  for (const VertexAttribute& attribute : desc.vertex.attributes) {
    if (attribute.location >= 64 || (locations & (std::uint64_t{1} << attribute.location)) != 0) {
      return core::fail(
          std::format("{}: vertex location {} is repeated or too large", name, attribute.location));
    }
    locations |= std::uint64_t{1} << attribute.location;
    if (std::uint64_t{attribute.offset} + vertexFormatBytes(attribute.format) >
        desc.vertex.stride) {
      return core::fail(std::format("{}: vertex location {} ends past the stride of {} bytes", name,
                                    attribute.location, desc.vertex.stride));
    }
  }
  return {};
}

namespace {

struct PipelinePair {
  VkPipeline single = VK_NULL_HANDLE;
  VkPipeline multisampled = VK_NULL_HANDLE;
};

VkShaderModule createShaderModule(VkDevice gpu, std::span<const std::uint32_t> spirv) {
  const VkShaderModuleCreateInfo moduleInfo{.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
                                            .pNext = nullptr,
                                            .flags = 0,
                                            .codeSize = spirv.size_bytes(),
                                            .pCode = spirv.data()};
  VkShaderModule module = VK_NULL_HANDLE;
  if (gpuCheck("vkCreateShaderModule", vkCreateShaderModule(gpu, &moduleInfo, nullptr, &module)) !=
      VK_SUCCESS) {
    return VK_NULL_HANDLE;
  }
  return module;
}

VkPipelineShaderStageCreateInfo shaderStage(VkShaderStageFlagBits stage, VkShaderModule module,
                                            const std::string& entry) {
  return {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
          .pNext = nullptr,
          .flags = 0,
          .stage = stage,
          .module = module,
          .pName = entry.c_str(),
          .pSpecializationInfo = nullptr};
}

std::vector<VkVertexInputAttributeDescription> vertexAttributes(const VertexLayout& vertex) {
  std::vector<VkVertexInputAttributeDescription> attributes;
  attributes.reserve(vertex.attributes.size());
  for (const VertexAttribute& attribute : vertex.attributes) {
    attributes.push_back({.location = attribute.location,
                          .binding = 0,
                          .format = toVulkan(attribute.format),
                          .offset = attribute.offset});
  }
  return attributes;
}

VkPipelineVertexInputStateCreateInfo
vertexInputState(std::uint32_t stride, const VkVertexInputBindingDescription& binding,
                 const std::vector<VkVertexInputAttributeDescription>& attributes) {
  VkPipelineVertexInputStateCreateInfo vertexInput{};
  vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
  if (stride != 0) {
    vertexInput.vertexBindingDescriptionCount = 1;
    vertexInput.pVertexBindingDescriptions = &binding;
    vertexInput.vertexAttributeDescriptionCount = static_cast<std::uint32_t>(attributes.size());
    vertexInput.pVertexAttributeDescriptions = attributes.data();
  }
  return vertexInput;
}

VkPipelineRasterizationStateCreateInfo rasterizationState(const GraphicsPipelineDesc& desc) {
  VkPipelineRasterizationStateCreateInfo rasterization{};
  rasterization.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
  rasterization.polygonMode = VK_POLYGON_MODE_FILL;
  rasterization.cullMode = toVulkan(desc.cull);
  rasterization.frontFace = desc.frontFace == FrontFace::CounterClockwise
                                ? VK_FRONT_FACE_COUNTER_CLOCKWISE
                                : VK_FRONT_FACE_CLOCKWISE;
  rasterization.depthBiasEnable = desc.depth.bias ? VK_TRUE : VK_FALSE;
  rasterization.lineWidth = 1.0F;
  return rasterization;
}

VkPipelineMultisampleStateCreateInfo singleSampleState() {
  return {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
      .pNext = nullptr,
      .flags = 0,
      .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
      .sampleShadingEnable = VK_FALSE,
      .minSampleShading = 0.0F,
      .pSampleMask = nullptr,
      .alphaToCoverageEnable = VK_FALSE,
      .alphaToOneEnable = VK_FALSE,
  };
}

VkPipelineDepthStencilStateCreateInfo depthStencilState(const GraphicsPipelineDesc& desc) {
  VkPipelineDepthStencilStateCreateInfo depthStencil{};
  depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
  depthStencil.depthTestEnable = desc.depth.test ? VK_TRUE : VK_FALSE;
  depthStencil.depthWriteEnable = desc.depth.write ? VK_TRUE : VK_FALSE;
  depthStencil.depthCompareOp = toVulkan(desc.depth.compare);
  return depthStencil;
}

std::vector<VkDynamicState> dynamicStatesOf(const GraphicsPipelineDesc& desc) {
  std::vector<VkDynamicState> dynamicStates{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
  if (desc.depth.bias) {
    dynamicStates.push_back(VK_DYNAMIC_STATE_DEPTH_BIAS);
  }
  return dynamicStates;
}

class PipelineBuild {
public:
  PipelineBuild(VkDevice gpu, VkPipelineCache cache, const GraphicsPipelineDesc& desc)
      : gpu_{gpu}, cache_{cache}, desc_{&desc} {}

  VkResult build(VkShaderModule module, VkPipelineLayout layout, PipelinePair& pair) const {
    // Vulkan wants the entry point names null-terminated.
    const std::string vertexEntry{desc_->vertexEntry};
    const std::string fragmentEntry{desc_->fragmentEntry};
    const std::array stages{shaderStage(VK_SHADER_STAGE_VERTEX_BIT, module, vertexEntry),
                            shaderStage(VK_SHADER_STAGE_FRAGMENT_BIT, module, fragmentEntry)};
    const VkVertexInputBindingDescription binding{
        .binding = 0, .stride = desc_->vertex.stride, .inputRate = VK_VERTEX_INPUT_RATE_VERTEX};
    const auto attributes = vertexAttributes(desc_->vertex);
    const auto vertexInput = vertexInputState(desc_->vertex.stride, binding, attributes);
    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology = toVulkan(desc_->topology);
    VkPipelineViewportStateCreateInfo viewport{};
    viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewport.viewportCount = 1;
    viewport.scissorCount = 1;
    const auto rasterization = rasterizationState(*desc_);
    VkPipelineMultisampleStateCreateInfo multisample = singleSampleState();
    const auto depthStencil = depthStencilState(*desc_);
    const VkPipelineColorBlendAttachmentState blendAttachment = toVulkan(desc_->blend);
    VkPipelineColorBlendStateCreateInfo blend{};
    blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    blend.attachmentCount = 1;
    blend.pAttachments = &blendAttachment;
    const std::vector<VkDynamicState> dynamicStates = dynamicStatesOf(*desc_);
    VkPipelineDynamicStateCreateInfo dynamic{};
    dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamic.dynamicStateCount = static_cast<std::uint32_t>(dynamicStates.size());
    dynamic.pDynamicStates = dynamicStates.data();
    const VkFormat colorFormat = toVulkan(desc_->colorFormat);
    VkPipelineRenderingCreateInfo rendering{};
    rendering.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachmentFormats = &colorFormat;
    rendering.depthAttachmentFormat = toVulkan(desc_->depthFormat);

    VkGraphicsPipelineCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    info.pNext = &rendering;
    info.stageCount = static_cast<std::uint32_t>(stages.size());
    info.pStages = stages.data();
    info.pVertexInputState = &vertexInput;
    info.pInputAssemblyState = &inputAssembly;
    info.pViewportState = &viewport;
    info.pRasterizationState = &rasterization;
    info.pMultisampleState = &multisample;
    info.pDepthStencilState = &depthStencil;
    info.pColorBlendState = &blend;
    info.pDynamicState = &dynamic;
    info.layout = layout;
    return buildWithFallback(info, multisample, pair);
  }

private:
  VkResult buildWithFallback(VkGraphicsPipelineCreateInfo& info,
                             VkPipelineMultisampleStateCreateInfo& multisample,
                             PipelinePair& pair) const {
    VkResult result = buildPair(0, info, multisample, pair);
    if (result != VK_SUCCESS && !gpuDeviceLost()) {
      // Some drivers fail while optimizing a shader: a slower pipeline beats not starting.
      core::logWarning("{}: pipeline build failed (Vulkan error {}, spirv {:#x}); retrying without "
                       "optimization",
                       desc_->name, static_cast<int>(result), gpuSpirvHash(desc_->spirv));
      destroy(pair);
      result = buildPair(VK_PIPELINE_CREATE_DISABLE_OPTIMIZATION_BIT, info, multisample, pair);
    }
    return result;
  }

  VkResult buildPair(VkPipelineCreateFlags flags, VkGraphicsPipelineCreateInfo& info,
                     VkPipelineMultisampleStateCreateInfo& multisample, PipelinePair& pair) const {
    info.flags = flags;
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkResult status =
        gpuCheck("vkCreateGraphicsPipelines",
                 vkCreateGraphicsPipelines(gpu_, cache_, 1, &info, nullptr, &pair.single));
    if (status == VK_SUCCESS && desc_->multisampled > 1) {
      // The same pipeline for multisampled targets: only the rasterization's sample count differs.
      multisample.rasterizationSamples = static_cast<VkSampleCountFlagBits>(desc_->multisampled);
      status =
          gpuCheck("vkCreateGraphicsPipelines (multisampled)",
                   vkCreateGraphicsPipelines(gpu_, cache_, 1, &info, nullptr, &pair.multisampled));
    }
    return status;
  }

  void destroy(PipelinePair& pair) const {
    if (pair.single != VK_NULL_HANDLE) {
      vkDestroyPipeline(gpu_, pair.single, nullptr);
    }
    if (pair.multisampled != VK_NULL_HANDLE) {
      vkDestroyPipeline(gpu_, pair.multisampled, nullptr);
    }
    pair = {};
  }

  VkDevice gpu_;
  VkPipelineCache cache_;
  const GraphicsPipelineDesc* desc_;
};

} // namespace

core::Result<GraphicsPipeline> GraphicsPipeline::create(Device& device, const BindlessTable& table,
                                                        const GraphicsPipelineDesc& desc) {
  if (auto valid = validate(desc); !valid) {
    return std::unexpected{valid.error()};
  }
  const VkDevice gpu = device.nativeHandles().device;
  const VkPipelineCache cache = device.state().pipelineCache.handle();
  if (device.lost()) {
    return core::fail(std::format("{}: the GPU device was lost", desc.name));
  }
  gpuNoteActivity(
      std::format("building pipeline '{}' (spirv {:#x})", desc.name, gpuSpirvHash(desc.spirv)));
  const VkShaderModule module = createShaderModule(gpu, desc.spirv);
  if (module == VK_NULL_HANDLE) {
    return core::fail(std::format("{}: could not create the shader module", desc.name));
  }

  PipelinePair pair;
  const auto started = std::chrono::steady_clock::now();
  const VkResult result =
      PipelineBuild{gpu, cache, desc}.build(module, table.pipelineLayout(), pair);
  vkDestroyShaderModule(gpu, module, nullptr);
  core::logDebug(
      "pipeline '{}' built in {:.1f} ms", desc.name,
      std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started)
          .count());
  if (result != VK_SUCCESS) {
    return core::fail(std::format("{}: could not create the pipeline (Vulkan error {})", desc.name,
                                  static_cast<int>(result)));
  }

  GraphicsPipeline pipeline{device};
  pipeline.layout_ = table.pipelineLayout();
  pipeline.depthBias_ = desc.depth.bias;
  pipeline.pipeline_ = pair.single;
  pipeline.multisampled_ = pair.multisampled;
  pipeline.multisampledSamples_ = desc.multisampled;
  return pipeline;
}

GraphicsPipeline::GraphicsPipeline(GraphicsPipeline&& other) noexcept
    : device_(std::exchange(other.device_, nullptr)),
      pipeline_(std::exchange(other.pipeline_, VK_NULL_HANDLE)),
      multisampled_(std::exchange(other.multisampled_, VK_NULL_HANDLE)),
      multisampledSamples_(std::exchange(other.multisampledSamples_, 1U)),
      layout_(std::exchange(other.layout_, VK_NULL_HANDLE)),
      depthBias_(std::exchange(other.depthBias_, false)) {}

GraphicsPipeline& GraphicsPipeline::operator=(GraphicsPipeline&& other) noexcept {
  if (this != &other) {
    release();
    device_ = std::exchange(other.device_, nullptr);
    pipeline_ = std::exchange(other.pipeline_, VK_NULL_HANDLE);
    multisampled_ = std::exchange(other.multisampled_, VK_NULL_HANDLE);
    multisampledSamples_ = std::exchange(other.multisampledSamples_, 1U);
    layout_ = std::exchange(other.layout_, VK_NULL_HANDLE);
    depthBias_ = std::exchange(other.depthBias_, false);
  }
  return *this;
}

GraphicsPipeline::~GraphicsPipeline() {
  release();
}

void GraphicsPipeline::release() {
  if (device_ == nullptr) {
    return;
  }
  device_->destroyLater([device = device_->nativeHandles().device, pipeline = pipeline_,
                         multisampled = multisampled_] {
    vkDestroyPipeline(device, pipeline, nullptr);
    if (multisampled != VK_NULL_HANDLE) {
      vkDestroyPipeline(device, multisampled, nullptr);
    }
  });
  device_ = nullptr;
}

} // namespace dwe::rhi
