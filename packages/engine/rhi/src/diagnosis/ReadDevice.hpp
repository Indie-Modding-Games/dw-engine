#pragma once

#include <RhiGpuDiagnosis.hpp>

#include <vulkan/vulkan.h>

#include <cstdint>

namespace dwe::rhi {

// What a GPU answers to an instance of `instanceVersion`. A feature its driver says nothing about
// is a missing one.
[[nodiscard]] DeviceFacts readDevice(VkPhysicalDevice physical, std::uint32_t instanceVersion);

} // namespace dwe::rhi
