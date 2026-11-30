#pragma once

#include <dwe/core/error.hpp>
#include <dwe/platform/window.hpp>

#include <VkBootstrap.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include "swapchain_config.hpp"

namespace dwe::rhi {

// The window's swapchain, its image views and one render-finished semaphore per image.
class Swapchain {
public:
  Swapchain() = default;
  Swapchain(const Swapchain&) = delete;
  Swapchain& operator=(const Swapchain&) = delete;
  Swapchain(Swapchain&&) = delete;
  Swapchain& operator=(Swapchain&&) = delete;
  ~Swapchain() = default;

  // Replaces the current one, which it is made from when the driver allows.
  core::Result<void> create(const SwapchainConfig& config);
  // Waits for the device and lets the swapchain go, so the window is free for another.
  void release();
  // Destroys everything; the device must still be there.
  void destroy();

  [[nodiscard]] VkSwapchainKHR handle() const { return swapchain_.swapchain; }
  [[nodiscard]] VkExtent2D extent() const { return swapchain_.extent; }
  [[nodiscard]] VkFormat format() const { return swapchain_.image_format; }
  [[nodiscard]] std::size_t imageCount() const { return images_.size(); }
  [[nodiscard]] VkImage image(std::uint32_t index) const { return images_.at(index); }
  [[nodiscard]] VkImageView view(std::uint32_t index) const { return views_.at(index); }
  [[nodiscard]] VkSemaphore renderFinished(std::uint32_t index) const {
    return renderFinished_.at(index);
  }
  // Whether its images can be copied from (FrameCapture).
  [[nodiscard]] bool copyable() const { return copyable_; }
  // The window size it was made for; its extent can differ when the surface clamps it.
  [[nodiscard]] platform::PixelSize windowSize() const { return windowSize_; }

private:
  core::Result<vkb::Swapchain> build(const SwapchainConfig& config, VkImageUsageFlags usage,
                                     const VkSurfaceCapabilitiesKHR& capabilities);
  void fitToWindow(vkb::Swapchain& made, const SwapchainConfig& config,
                   const VkSurfaceCapabilitiesKHR& capabilities) const;
  core::Result<void> createRenderFinished();
  void destroyRenderFinished();
  void drop();

  VkDevice device_ = VK_NULL_HANDLE;
  vkb::Swapchain swapchain_;
  std::vector<VkImage> images_;
  std::vector<VkImageView> views_;
  // Presentation waits on the semaphore of the image it presents.
  std::vector<VkSemaphore> renderFinished_;
  bool copyable_ = false;
  platform::PixelSize windowSize_{.width = 0, .height = 0};
};

} // namespace dwe::rhi
