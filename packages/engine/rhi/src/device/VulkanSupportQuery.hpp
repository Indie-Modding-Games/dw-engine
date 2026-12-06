#pragma once

#include <RhiDevice.hpp>
#include <VulkanPath.hpp>

#include <vulkan/vulkan.h>

#include <cstdint>

namespace dwe::rhi {

// What the GPU and the loader offer of Vulkan 1.4 (chooseVulkanPath decides from it).
[[nodiscard]] VulkanSupport querySupport(VkPhysicalDevice physicalDevice,
                                         std::uint32_t instanceVersion, bool instance14);

// Logs the path the device took and why.
void logVulkanPath(const VulkanChoice& choice, const VulkanSupport& support,
                   const DeviceDesc& desc);

} // namespace dwe::rhi
