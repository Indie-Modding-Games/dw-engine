#pragma once

#include <dwe/platform/window.hpp>

#include <VkBootstrap.h>

namespace dwe::rhi {

// What a swapchain is made for: the device, the window's surface and size, and vsync.
struct SwapchainConfig {
  const vkb::Device* device = nullptr;
  VkSurfaceKHR surface = VK_NULL_HANDLE;
  platform::PixelSize size{.width = 0, .height = 0};
  bool vsync = true;
};

} // namespace dwe::rhi
