#include "swapchain/SwapchainImages.hpp"

#include <RhiGpuReport.hpp>

#include <string>

#include "messages.hpp"

namespace dwe::rhi {

core::Result<void> SwapchainImages::create(VkDevice device, vkb::Swapchain& swapchain) {
  device_ = device;
  images_ = swapchain.get_images().value();
  views_ = swapchain.get_image_views().value();
  destroySemaphores();
  renderFinished_.assign(images_.size(), VK_NULL_HANDLE);
  const VkSemaphoreCreateInfo semaphoreInfo{
      .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, .pNext = nullptr, .flags = 0};
  for (VkSemaphore& semaphore : renderFinished_) {
    if (gpuCheck("vkCreateSemaphore (render finished)",
                 vkCreateSemaphore(device_, &semaphoreInfo, nullptr, &semaphore)) != VK_SUCCESS) {
      return core::fail(std::string{messages::CannotCreateRenderFinished});
    }
  }
  return {};
}

void SwapchainImages::dropViews(vkb::Swapchain& swapchain) {
  if (!views_.empty()) {
    swapchain.destroy_image_views(views_);
    views_.clear();
  }
  images_.clear();
}

void SwapchainImages::destroySemaphores() {
  for (VkSemaphore semaphore : renderFinished_) {
    vkDestroySemaphore(device_, semaphore, nullptr);
  }
  renderFinished_.clear();
}

} // namespace dwe::rhi
