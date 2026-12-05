#pragma once

#include <RhiDevice.hpp>
#include <RhiGpuReport.hpp>
#include <RhiValidationLog.hpp>
#include <VulkanPath.hpp>

#include <VkBootstrap.h>
#include <vk_mem_alloc.h>

#include <cstdint>
#include <memory>

#include "device/Sync2Calls.hpp"

namespace dwe::rhi {

// The instance, the window's surface, the chosen GPU and what the device made on it: its queue,
// its entry points, its memory allocator and the diagnostics it enabled.
struct GpuContext {
  vkb::Instance instance;
  VkSurfaceKHR surface = VK_NULL_HANDLE;
  vkb::PhysicalDevice physicalDevice;
  vkb::Device device;
  VkQueue queue = VK_NULL_HANDLE;
  std::uint32_t queueFamily = 0;
  VulkanChoice vulkan;
  Sync2Calls calls;
  VmaAllocator allocator = VK_NULL_HANDLE;
  GpuDiagnostics diagnostics;
  // Set when the validation layer was requested and is installed.
  std::shared_ptr<ValidationLog> validation;
};

} // namespace dwe::rhi
