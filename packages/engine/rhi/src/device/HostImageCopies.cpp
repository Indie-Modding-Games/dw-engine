#include "device/HostImageCopies.hpp"

#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <VulkanPath.hpp>

#include <algorithm>
#include <cstdint>
#include <span>

#include "messages.hpp"

namespace dwe::rhi {
namespace {

bool hasHostTransferFeature(VkPhysicalDevice physicalDevice, VkFormat format) {
  // NOLINTNEXTLINE(bugprone-invalid-enum-default-initialization): Vulkan fills it in.
  VkFormatProperties3 features3{};
  features3.sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_3;
  VkFormatProperties2 features{};
  features.sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2;
  features.pNext = &features3;
  vkGetPhysicalDeviceFormatProperties2(physicalDevice, format, &features);
  return (features3.optimalTilingFeatures & VK_FORMAT_FEATURE_2_HOST_IMAGE_TRANSFER_BIT) != 0;
}

// Fills in whether the image format takes host copies, and whether they keep its optimal layout.
void queryImageFormat(VkPhysicalDevice physicalDevice, VkFormat format, VkImageUsageFlags usage,
                      HostCopyFormatSupport& support) {
  VkHostImageCopyDevicePerformanceQuery performance{};
  performance.sType = VK_STRUCTURE_TYPE_HOST_IMAGE_COPY_DEVICE_PERFORMANCE_QUERY;
  VkImageFormatProperties2 properties{};
  properties.sType = VK_STRUCTURE_TYPE_IMAGE_FORMAT_PROPERTIES_2;
  properties.pNext = &performance;
  VkPhysicalDeviceImageFormatInfo2 info{};
  info.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_FORMAT_INFO_2;
  info.format = format;
  info.type = VK_IMAGE_TYPE_2D;
  info.tiling = VK_IMAGE_TILING_OPTIMAL;
  info.usage = usage | VK_IMAGE_USAGE_HOST_TRANSFER_BIT;
  support.imageFormatSupported =
      vkGetPhysicalDeviceImageFormatProperties2(physicalDevice, &info, &properties) == VK_SUCCESS;
  support.optimalDeviceAccess = performance.optimalDeviceAccess == VK_TRUE;
}

// The memory types of a color image depend only on its tiling, a few create flags and whether it
// has HOST_TRANSFER usage, so a 1x1 image stands for every size.
std::uint32_t memoryTypesOf(VkDevice device, PFN_vkGetDeviceImageMemoryRequirements requirementsOf,
                            VkFormat format, VkImageUsageFlags usage) {
  const VkImageCreateInfo image{.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
                                .pNext = nullptr,
                                .flags = 0,
                                .imageType = VK_IMAGE_TYPE_2D,
                                .format = format,
                                .extent = {.width = 1, .height = 1, .depth = 1},
                                .mipLevels = 1,
                                .arrayLayers = 1,
                                .samples = VK_SAMPLE_COUNT_1_BIT,
                                .tiling = VK_IMAGE_TILING_OPTIMAL,
                                .usage = usage,
                                .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
                                .queueFamilyIndexCount = 0,
                                .pQueueFamilyIndices = nullptr,
                                .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
  VkDeviceImageMemoryRequirements query{};
  query.sType = VK_STRUCTURE_TYPE_DEVICE_IMAGE_MEMORY_REQUIREMENTS;
  query.pCreateInfo = &image;
  VkMemoryRequirements2 requirements{};
  requirements.sType = VK_STRUCTURE_TYPE_MEMORY_REQUIREMENTS_2;
  requirementsOf(device, &query, &requirements);
  return requirements.memoryRequirements.memoryTypeBits;
}

} // namespace

bool HostImageCopies::load(VkPhysicalDevice physicalDevice, VkDevice device) {
  physicalDevice_ = physicalDevice;
  device_ = device;
  calls_ = {.transitionLayout = reinterpret_cast<PFN_vkTransitionImageLayout>(
                vkGetDeviceProcAddr(device, "vkTransitionImageLayout")),
            .copyToImage = reinterpret_cast<PFN_vkCopyMemoryToImage>(
                vkGetDeviceProcAddr(device, "vkCopyMemoryToImage"))};
  imageMemoryRequirements_ = reinterpret_cast<PFN_vkGetDeviceImageMemoryRequirements>(
      vkGetDeviceProcAddr(device, "vkGetDeviceImageMemoryRequirements"));
  enabled_ = calls_.transitionLayout != nullptr && calls_.copyToImage != nullptr &&
             imageMemoryRequirements_ != nullptr;
  return enabled_;
}

std::optional<HostImageCopy> HostImageCopies::find(VkFormat format, VkImageUsageFlags usage) {
  if (!enabled_) {
    return std::nullopt;
  }
  const std::lock_guard lock(mutex_);
  if (!decision(format, usage).usable) {
    return std::nullopt;
  }
  return calls_;
}

void HostImageCopies::refuse(VkFormat format, VkImageUsageFlags usage) {
  const std::lock_guard lock(mutex_);
  decision(format, usage).usable = false;
}

HostImageCopies::Decision& HostImageCopies::decision(VkFormat format, VkImageUsageFlags usage) {
  const auto made = std::ranges::find_if(decisions_, [&](const Decision& decided) {
    return decided.format == format && decided.usage == usage;
  });
  if (made != decisions_.end()) {
    return *made;
  }
  HostCopyFormatSupport support{.hostTransferFeature =
                                    hasHostTransferFeature(physicalDevice_, format),
                                .imageFormatSupported = false,
                                .optimalDeviceAccess = false,
                                .keepsDeviceMemory = false};
  if (support.hostTransferFeature) {
    queryImageFormat(physicalDevice_, format, usage, support);
  }
  if (support.imageFormatSupported && support.optimalDeviceAccess) {
    VkPhysicalDeviceMemoryProperties memory{};
    vkGetPhysicalDeviceMemoryProperties(physicalDevice_, &memory);
    support.keepsDeviceMemory =
        hostCopyKeepsDeviceMemory(std::span{memory.memoryTypes}.first(memory.memoryTypeCount),
                                  memoryTypesOf(device_, imageMemoryRequirements_, format, usage),
                                  memoryTypesOf(device_, imageMemoryRequirements_, format,
                                                usage | VK_IMAGE_USAGE_HOST_TRANSFER_BIT));
    if (!support.keepsDeviceMemory) {
      core::logInfo("{}", core::formatMessage(messages::HostCopyOutOfDeviceMemory,
                                              static_cast<std::int32_t>(format), usage));
    }
  }
  return decisions_.emplace_back(
      Decision{.format = format, .usage = usage, .usable = hostCopyFormatUsable(support)});
}

} // namespace dwe::rhi
