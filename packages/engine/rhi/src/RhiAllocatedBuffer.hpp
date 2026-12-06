#pragma once

#include <RhiDevice.hpp>

#include <vulkan/vulkan.h>

#include <expected>

VK_DEFINE_HANDLE(VmaAllocation)

struct VmaAllocationCreateInfo;
struct VmaAllocationInfo;

namespace dwe::rhi {

// A buffer and its memory from the device's allocator. Releasing it hands both to
// Device::destroyLater, so a frame still reading it on the GPU finishes first.
class AllocatedBuffer {
public:
  AllocatedBuffer() = default;

  // Fails with the allocator's error. allocated, when given, receives the new memory's details.
  static std::expected<AllocatedBuffer, VkResult> create(Device& device,
                                                         const VkBufferCreateInfo& buffer,
                                                         const VmaAllocationCreateInfo& allocation,
                                                         VmaAllocationInfo* allocated = nullptr);

  AllocatedBuffer(const AllocatedBuffer&) = delete;
  AllocatedBuffer& operator=(const AllocatedBuffer&) = delete;
  AllocatedBuffer(AllocatedBuffer&& other) noexcept;
  AllocatedBuffer& operator=(AllocatedBuffer&& other) noexcept;
  ~AllocatedBuffer();

  [[nodiscard]] VkBuffer native() const { return buffer_; }
  [[nodiscard]] VmaAllocation allocation() const { return allocation_; }

private:
  void release();

  Device* device_ = nullptr;
  VkBuffer buffer_ = VK_NULL_HANDLE;
  VmaAllocation allocation_ = VK_NULL_HANDLE;
};

} // namespace dwe::rhi
