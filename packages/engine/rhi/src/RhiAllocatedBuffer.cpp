#include <RhiAllocatedBuffer.hpp>

#include <vk_mem_alloc.h>

#include <utility>

#include "device/DeviceState.hpp"

namespace dwe::rhi {

std::expected<AllocatedBuffer, VkResult>
AllocatedBuffer::create(Device& device, const VkBufferCreateInfo& buffer,
                        const VmaAllocationCreateInfo& allocation, VmaAllocationInfo* allocated) {
  AllocatedBuffer made;
  if (const VkResult result = vmaCreateBuffer(device.state().gpu.allocator, &buffer, &allocation,
                                              &made.buffer_, &made.allocation_, allocated);
      result != VK_SUCCESS) {
    return std::unexpected{result};
  }
  made.device_ = &device;
  return made;
}

AllocatedBuffer::AllocatedBuffer(AllocatedBuffer&& other) noexcept
    : device_(std::exchange(other.device_, nullptr)),
      buffer_(std::exchange(other.buffer_, VK_NULL_HANDLE)),
      allocation_(std::exchange(other.allocation_, VK_NULL_HANDLE)) {}

AllocatedBuffer& AllocatedBuffer::operator=(AllocatedBuffer&& other) noexcept {
  if (this != &other) {
    release();
    device_ = std::exchange(other.device_, nullptr);
    buffer_ = std::exchange(other.buffer_, VK_NULL_HANDLE);
    allocation_ = std::exchange(other.allocation_, VK_NULL_HANDLE);
  }
  return *this;
}

AllocatedBuffer::~AllocatedBuffer() {
  release();
}

void AllocatedBuffer::release() {
  if (device_ == nullptr || buffer_ == VK_NULL_HANDLE) {
    return;
  }
  device_->destroyLater(
      [allocator = device_->state().gpu.allocator, buffer = buffer_, allocation = allocation_] {
        vmaDestroyBuffer(allocator, buffer, allocation);
      });
  device_ = nullptr;
  buffer_ = VK_NULL_HANDLE;
  allocation_ = VK_NULL_HANDLE;
}

} // namespace dwe::rhi
