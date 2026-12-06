#pragma once

#include <CoreError.hpp>
#include <RhiBindless.hpp>
#include <RhiDevice.hpp>
#include <RhiImage.hpp>

#include <vulkan/vulkan.h>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>

namespace dwe::rhi {

// Points the shaders' texture `slot` of `set` at `view`. Free of the table: the deferred resets of
// BindlessTable::remove may run after it is gone.
void writeBindlessView(VkDevice device, VkDescriptorSet set, std::uint32_t slot, VkImageView view);

// The Vulkan side of the bindless table: its samplers, set layout, pool, set and pipeline layout,
// and the white texel every free slot shows. Released after the frames in flight.
class BindlessDescriptors {
public:
  // `maxAnisotropy` is the GPU's limit for the linear samplers.
  static core::Result<std::unique_ptr<BindlessDescriptors>>
  create(Device& device, std::uint32_t capacity, float maxAnisotropy);

  BindlessDescriptors(const BindlessDescriptors&) = delete;
  BindlessDescriptors& operator=(const BindlessDescriptors&) = delete;
  BindlessDescriptors(BindlessDescriptors&&) = delete;
  BindlessDescriptors& operator=(BindlessDescriptors&&) = delete;
  ~BindlessDescriptors();

  void write(std::uint32_t slot, VkImageView view) const;

  [[nodiscard]] VkPipelineLayout pipelineLayout() const { return pipelineLayout_; }
  [[nodiscard]] VkDescriptorSet set() const { return set_; }
  [[nodiscard]] VkImageView fallbackView() const { return fallback_->view(); }

private:
  explicit BindlessDescriptors(Device& device) : device_(&device) {}

  core::Result<void> createSetLayout(std::uint32_t capacity);
  core::Result<void> createSet(std::uint32_t capacity);
  core::Result<void> createFallback(std::uint32_t capacity);

  // Declared first, so it is retired after the set.
  std::optional<Image> fallback_;
  Device* device_;
  VkDescriptorSetLayout setLayout_ = VK_NULL_HANDLE;
  VkDescriptorPool pool_ = VK_NULL_HANDLE;
  VkDescriptorSet set_ = VK_NULL_HANDLE;
  VkPipelineLayout pipelineLayout_ = VK_NULL_HANDLE;
  std::array<VkSampler, SamplerKindCount> samplers_{};
};

} // namespace dwe::rhi
