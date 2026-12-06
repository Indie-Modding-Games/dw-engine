#pragma once

#include <RhiDevice.hpp>

#include <vulkan/vulkan.h>

#include <mutex>
#include <optional>
#include <vector>

namespace dwe::rhi {

// The Vulkan 1.4 host image copy entry points of a device, and which formats and usages they may
// write: decided once per format and usage, then kept.
class HostImageCopies {
public:
  // Loads the entry points; false when the driver lacks one, which leaves host copies off. Without
  // a load they are off too.
  bool load(VkPhysicalDevice physicalDevice, VkDevice device);

  // The entry points when images of this format and usage can be written from the CPU.
  [[nodiscard]] std::optional<HostImageCopy> find(VkFormat format, VkImageUsageFlags usage);
  // An image of this format and usage could not be made for host copies: later ones take the
  // staging upload.
  void refuse(VkFormat format, VkImageUsageFlags usage);

private:
  struct Decision {
    VkFormat format;
    VkImageUsageFlags usage;
    bool usable;
  };

  Decision& decision(VkFormat format, VkImageUsageFlags usage);

  VkPhysicalDevice physicalDevice_ = VK_NULL_HANDLE;
  VkDevice device_ = VK_NULL_HANDLE;
  HostImageCopy calls_{.transitionLayout = nullptr, .copyToImage = nullptr};
  PFN_vkGetDeviceImageMemoryRequirements imageMemoryRequirements_ = nullptr;
  bool enabled_ = false;
  std::mutex mutex_;
  std::vector<Decision> decisions_;
};

} // namespace dwe::rhi
