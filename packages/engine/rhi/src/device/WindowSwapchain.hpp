#pragma once

#include <CoreError.hpp>
#include <PlatformWindow.hpp>

#include <vulkan/vulkan.h>

#include <cstdint>
#include <optional>
#include <string_view>

#include "device/GpuContext.hpp"
#include "swapchain/swapchain.hpp"
#include "swapchain/swapchain_response.hpp"

namespace dwe::rhi {

// The window's swapchain: rebuilt when the window changes size, when vsync changes or when
// presentation reports it stale, and made on a new surface when the surface is lost.
class WindowSwapchain {
public:
  WindowSwapchain(const platform::Window& window, GpuContext& gpu, bool vsync)
      : window_(&window), gpu_(&gpu), vsync_(vsync) {}

  core::Result<void> create();
  void destroy() { swapchain_.destroy(); }

  // Makes the swapchain fit the window before a frame. Returns the window's size, or nothing when
  // there is nothing to draw into (minimized, or the surface or swapchain could not be made).
  std::optional<platform::PixelSize> prepare();
  // The index of the next image, which signals `acquired`; nothing when the frame is skipped.
  std::optional<std::uint32_t> acquire(VkSemaphore acquired, platform::PixelSize size);
  void present(std::uint32_t imageIndex);

  void setVsync(bool vsync);
  [[nodiscard]] bool vsync() const { return vsync_; }
  [[nodiscard]] const Swapchain& swapchain() const { return swapchain_; }

private:
  bool recreateSurface();
  void respond(const SwapchainResponse& response, std::string_view call, VkResult result);

  const platform::Window* window_;
  GpuContext* gpu_;
  bool vsync_;
  Swapchain swapchain_;
  bool stale_ = false;
  bool surfaceLost_ = false;
};

} // namespace dwe::rhi
