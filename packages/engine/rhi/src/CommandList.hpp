#pragma once

#include <RhiBindless.hpp>
#include <RhiBuffer.hpp>
#include <RhiImage.hpp>
#include <RhiImageCommands.hpp>
#include <RhiPipeline.hpp>
#include <RhiTypes.hpp>
#include <UploadRing.hpp>

#include <vulkan/vulkan.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <type_traits>

namespace dwe::rhi {

struct ColorAttachment {
  VkImageView view = VK_NULL_HANDLE;
  // Clears the target to this color, or keeps what it holds when empty.
  std::optional<std::array<float, 4>> clear;
  // For a multisampled target: the single-sampled image (in the attachment layout) its samples are
  // averaged into at the end of the rendering; the target's own samples are then not kept.
  VkImageView resolve = VK_NULL_HANDLE;
};

struct DepthAttachment {
  VkImageView view = VK_NULL_HANDLE;
  // Clears the target to this depth (1 is the far plane), or keeps what it holds when empty.
  std::optional<float> clear = 1.0F;
};

// The targets of one dynamic rendering pass, already in the attachment layouts.
struct RenderingDesc {
  Extent extent{};
  ColorAttachment color{};
  // No depth target when its view is null.
  DepthAttachment depth{};
  // Samples per pixel of the targets: bindPipeline picks the pipelines' variant for it.
  std::uint32_t samples = 1;
};

// Records draws into a frame's command buffer: the global descriptor set, pipelines, dynamic state,
// push constants, vertex and index buffers, besides the image commands of ImageCommands. A thin
// layer over Vulkan, so the render module and its drawers never call it directly.
class CommandList : public ImageCommands {
public:
  // Wraps commands, which must be recording, and binds the bindless table to it.
  CommandList(VkCommandBuffer commands, const BindlessTable& table);

  void beginRendering(const RenderingDesc& desc);
  void endRendering();

  // Binds a pipeline. Pipelines made with DepthState::bias start with no bias: call setDepthBias
  // after this.
  void bindPipeline(const GraphicsPipeline& pipeline);
  void setViewport(const Viewport& viewport);
  // Clipped to the current rendering's target: off-target rectangles are fine.
  void setScissor(const Rect& scissor);
  // Only for pipelines made with DepthState::bias.
  void setDepthBias(float constantFactor, float slopeFactor);

  // Sets the push constants (at most PushConstantBytes) of every stage.
  void pushConstants(std::span<const std::byte> data, std::uint32_t offset = 0);

  template <typename T>
    requires std::is_trivially_copyable_v<T>
  void pushConstants(const T& value) {
    static_assert(sizeof(T) <= PushConstantBytes,
                  "push constants are limited to PushConstantBytes");
    pushConstants(std::as_bytes(std::span{&value, 1}));
  }

  void bindVertexBuffer(const Buffer& buffer, std::size_t offset = 0);
  void bindVertexBuffer(const UploadAllocation& allocation) {
    bindVertexBuffer(*allocation.buffer, allocation.offset);
  }
  void bindIndexBuffer(const Buffer& buffer, IndexType type, std::size_t offset = 0);
  void bindIndexBuffer(const UploadAllocation& allocation, IndexType type) {
    bindIndexBuffer(*allocation.buffer, type, allocation.offset);
  }

  void draw(std::uint32_t vertexCount, std::uint32_t firstVertex = 0,
            std::uint32_t instanceCount = 1, std::uint32_t firstInstance = 0);
  void drawIndexed(std::uint32_t indexCount, std::uint32_t firstIndex = 0,
                   std::int32_t vertexOffset = 0, std::uint32_t instanceCount = 1,
                   std::uint32_t firstInstance = 0);

private:
  VkPipelineLayout layout_;
  // The target of the current rendering, which scissors are clipped to.
  Extent target_;
  // Its samples per pixel.
  std::uint32_t samples_ = 1;
};

} // namespace dwe::rhi
