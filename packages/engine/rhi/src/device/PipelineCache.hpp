#pragma once

#include <vulkan/vulkan.h>

#include <cstddef>
#include <filesystem>

namespace dwe::rhi {

// The device's compiled pipelines, kept in a file between runs (DeviceDesc::pipelineCacheFile).
class PipelineCache {
public:
  // Starts from `file` when the same GPU and driver wrote it, else empty. With no cache made,
  // handle() stays null and pipelines are built without one.
  void create(VkPhysicalDevice physicalDevice, VkDevice device, std::filesystem::path file);
  // Writes the cache to its file when it grew since it was read or last written.
  void save();
  void destroy();

  [[nodiscard]] VkPipelineCache handle() const { return cache_; }

private:
  VkDevice device_ = VK_NULL_HANDLE;
  VkPipelineCache cache_ = VK_NULL_HANDLE;
  std::filesystem::path file_;
  std::size_t savedBytes_ = 0;
};

} // namespace dwe::rhi
