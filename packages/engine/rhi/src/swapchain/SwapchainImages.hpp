#pragma once

#include <CoreError.hpp>

#include <VkBootstrap.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace dwe::rhi {

// A swapchain's images, their views and one render-finished semaphore per image: presentation
// waits on the semaphore of the image it presents.
class SwapchainImages {
public:
  SwapchainImages() = default;
  SwapchainImages(const SwapchainImages&) = delete;
  SwapchainImages& operator=(const SwapchainImages&) = delete;
  SwapchainImages(SwapchainImages&&) = delete;
  SwapchainImages& operator=(SwapchainImages&&) = delete;
  ~SwapchainImages() = default;

  core::Result<void> create(VkDevice device, vkb::Swapchain& swapchain);
  void dropViews(vkb::Swapchain& swapchain);
  void destroySemaphores();

  [[nodiscard]] std::size_t count() const { return images_.size(); }
  [[nodiscard]] VkImage image(std::uint32_t index) const { return images_.at(index); }
  [[nodiscard]] VkImageView view(std::uint32_t index) const { return views_.at(index); }
  [[nodiscard]] VkSemaphore renderFinished(std::uint32_t index) const {
    return renderFinished_.at(index);
  }

private:
  VkDevice device_ = VK_NULL_HANDLE;
  std::vector<VkImage> images_;
  std::vector<VkImageView> views_;
  std::vector<VkSemaphore> renderFinished_;
};

} // namespace dwe::rhi
