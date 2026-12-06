#include <CommandList.hpp>
#include <CoreAssert.hpp>
#include <RhiGpuReport.hpp>

#include <format>

#include "VulkanCalls.hpp"
#include "device/DeviceState.hpp"

namespace dwe::rhi {

CommandList::CommandList(VkCommandBuffer commands, const BindlessTable& table)
    : ImageCommands(commands, table.device().state().gpu.calls), layout_(table.pipelineLayout()) {
  const VkDescriptorSet set = table.descriptorSet();
  vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, layout_, 0, 1, &set, 0,
                          nullptr);
}

void CommandList::beginRendering(const RenderingDesc& desc) {
  target_ = desc.extent;
  samples_ = desc.samples;
  VkRenderingAttachmentInfo color{};
  color.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
  color.imageView = desc.color.view;
  color.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
  color.loadOp = desc.color.clear ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
  color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
  if (desc.color.resolve != VK_NULL_HANDLE) {
    color.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT;
    color.resolveImageView = desc.color.resolve;
    color.resolveImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    // Only the averaged pixels are needed after the rendering.
    color.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
  }
  if (desc.color.clear) {
    const auto& [red, green, blue, alpha] = *desc.color.clear;
    color.clearValue.color = {{red, green, blue, alpha}};
  }

  VkRenderingAttachmentInfo depth{};
  depth.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
  depth.imageView = desc.depth.view;
  depth.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
  depth.loadOp = desc.depth.clear ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
  // The depth is only needed within the frame.
  depth.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
  depth.clearValue.depthStencil = {.depth = desc.depth.clear.value_or(1.0F), .stencil = 0};

  VkRenderingInfo rendering{};
  rendering.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
  rendering.renderArea = {.offset = {.x = 0, .y = 0},
                          .extent = {.width = desc.extent.width, .height = desc.extent.height}};
  rendering.layerCount = 1;
  rendering.colorAttachmentCount = 1;
  rendering.pColorAttachments = &color;
  rendering.pDepthAttachment = desc.depth.view != VK_NULL_HANDLE ? &depth : nullptr;
  gpuNoteActivity(std::format("dynamic rendering: {}x{}{}{} at {} samples", desc.extent.width,
                              desc.extent.height, desc.depth.view ? " with depth" : "",
                              desc.color.resolve ? " resolving the color" : "", desc.samples));
  calls().beginRendering(native(), &rendering);
}

void CommandList::endRendering() {
  calls().endRendering(native());
  gpuMarker(native(), GpuWork::Frame);
}

void CommandList::bindPipeline(const GraphicsPipeline& pipeline) {
  DWE_ASSERT(pipeline.layout() == layout_);
  DWE_ASSERT(samples_ == 1 || pipeline.multisampledSamples() == samples_);
  vkCmdBindPipeline(native(), VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.native(samples_));
  if (pipeline.hasDepthBias()) {
    // Dynamic state outlives the pipeline: without this the bias of an earlier draw would carry
    // over.
    setDepthBias(0.0F, 0.0F);
  }
}

void CommandList::setViewport(const Viewport& viewport) {
  const VkViewport area{.x = viewport.x,
                        .y = viewport.y,
                        .width = viewport.width,
                        .height = viewport.height,
                        .minDepth = viewport.minDepth,
                        .maxDepth = viewport.maxDepth};
  vkCmdSetViewport(native(), 0, 1, &area);
}

void CommandList::setScissor(const Rect& scissor) {
  const Rect clipped = clampToExtent(scissor, target_);
  const VkRect2D rect{.offset = {.x = clipped.x, .y = clipped.y},
                      .extent = {.width = clipped.width, .height = clipped.height}};
  vkCmdSetScissor(native(), 0, 1, &rect);
}

void CommandList::setDepthBias(float constantFactor, float slopeFactor) {
  vkCmdSetDepthBias(native(), constantFactor, 0.0F, slopeFactor);
}

void CommandList::pushConstants(std::span<const std::byte> data, std::uint32_t offset) {
  DWE_ASSERT(offset + data.size() <= PushConstantBytes);
  vkCmdPushConstants(native(), layout_, VK_SHADER_STAGE_ALL_GRAPHICS, offset,
                     static_cast<std::uint32_t>(data.size()), data.data());
}

void CommandList::bindVertexBuffer(const Buffer& buffer, std::size_t offset) {
  const VkBuffer vertices = buffer.native();
  const VkDeviceSize nativeOffset = offset;
  vkCmdBindVertexBuffers(native(), 0, 1, &vertices, &nativeOffset);
}

void CommandList::bindIndexBuffer(const Buffer& buffer, IndexType type, std::size_t offset) {
  vkCmdBindIndexBuffer(native(), buffer.native(), offset,
                       type == IndexType::Uint16 ? VK_INDEX_TYPE_UINT16 : VK_INDEX_TYPE_UINT32);
}

void CommandList::draw(std::uint32_t vertexCount, std::uint32_t firstVertex,
                       std::uint32_t instanceCount, std::uint32_t firstInstance) {
  vkCmdDraw(native(), vertexCount, instanceCount, firstVertex, firstInstance);
}

void CommandList::drawIndexed(std::uint32_t indexCount, std::uint32_t firstIndex,
                              std::int32_t vertexOffset, std::uint32_t instanceCount,
                              std::uint32_t firstInstance) {
  vkCmdDrawIndexed(native(), indexCount, instanceCount, firstIndex, vertexOffset, firstInstance);
}

} // namespace dwe::rhi
