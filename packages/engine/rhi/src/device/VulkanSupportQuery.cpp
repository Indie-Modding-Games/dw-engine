#include "device/VulkanSupportQuery.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <format>
#include <string>
#include <vector>

namespace dwe::rhi {
namespace {

std::string versionText(std::uint32_t version) {
  return std::format("{}.{}.{}", VK_API_VERSION_MAJOR(version), VK_API_VERSION_MINOR(version),
                     VK_API_VERSION_PATCH(version));
}

bool hostCopiesToShaderRead(VkPhysicalDevice physicalDevice) {
  VkPhysicalDeviceHostImageCopyProperties hostCopy{};
  hostCopy.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_HOST_IMAGE_COPY_PROPERTIES;
  VkPhysicalDeviceProperties2 properties2{};
  properties2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
  properties2.pNext = &hostCopy;
  vkGetPhysicalDeviceProperties2(physicalDevice, &properties2);
  std::vector<VkImageLayout> dstLayouts(hostCopy.copyDstLayoutCount);
  hostCopy.copySrcLayoutCount = 0;
  hostCopy.pCopyDstLayouts = dstLayouts.data();
  vkGetPhysicalDeviceProperties2(physicalDevice, &properties2);
  dstLayouts.resize(hostCopy.copyDstLayoutCount);
  return std::ranges::find(dstLayouts, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) !=
         dstLayouts.end();
}

} // namespace

VulkanSupport querySupport(VkPhysicalDevice physicalDevice, std::uint32_t instanceVersion,
                           bool instance14) {
  // NOLINTNEXTLINE(bugprone-invalid-enum-default-initialization): Vulkan fills it in.
  VkPhysicalDeviceProperties properties{};
  vkGetPhysicalDeviceProperties(physicalDevice, &properties);
  VulkanSupport support{.instanceVersion = instanceVersion,
                        .deviceVersion = properties.apiVersion,
                        .hostImageCopy = false,
                        .hostCopyToShaderRead = false};
  if (!instance14 || !versionAtLeast(properties.apiVersion, 1, 4)) {
    return support;
  }
  VkPhysicalDeviceVulkan14Features features14{};
  features14.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES;
  VkPhysicalDeviceFeatures2 features{};
  features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
  features.pNext = &features14;
  vkGetPhysicalDeviceFeatures2(physicalDevice, &features);
  support.hostImageCopy = features14.hostImageCopy == VK_TRUE;
  if (support.hostImageCopy) {
    support.hostCopyToShaderRead = hostCopiesToShaderRead(physicalDevice);
  }
  return support;
}

void logVulkanPath(const VulkanChoice& choice, const VulkanSupport& support,
                   const DeviceDesc& desc) {
  std::string why;
  if (desc.compatibleMode) {
    why = "compatible mode, the extensions of 1.3";
  } else if (desc.forceVulkan13) {
    why = "1.4 turned off by --vulkan13";
  } else if (choice.path == VulkanPath::Core14) {
    why = choice.hostImageCopy ? "host image copy on" : "host image copy off";
  } else {
    why = "the driver or loader is older than 1.4";
  }
  core::logInfo("vulkan: {} path ({}; device {}, loader {})", vulkanPathName(choice.path), why,
                versionText(support.deviceVersion), versionText(support.instanceVersion));
}

} // namespace dwe::rhi
