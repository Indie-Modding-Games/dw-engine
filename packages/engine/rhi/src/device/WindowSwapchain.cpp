#include "device/WindowSwapchain.hpp"

#include <CoreLog.hpp>
#include <RhiGpuReport.hpp>

#include "device/WindowSurface.hpp"
#include "messages.hpp"
#include "swapchain/swapchain_platform.hpp"
#include "swapchain/swapchain_results.hpp"

namespace dwe::rhi {

core::Result<void> WindowSwapchain::create() {
  auto created = swapchain_.create({.device = &gpu_->device,
                                    .surface = gpu_->surface,
                                    .size = window_->pixelSize(),
                                    .vsync = vsync_});
  if (created) {
    stale_ = false;
  }
  return created;
}

std::optional<platform::PixelSize> WindowSwapchain::prepare() {
  if (surfaceLost_ && !recreateSurface()) {
    return std::nullopt;
  }
  const platform::PixelSize size = window_->pixelSize();
  if (size.width <= 0 || size.height <= 0) {
    return std::nullopt;
  }
  const platform::PixelSize made = swapchain_.windowSize();
  const bool resized = size.width != made.width || size.height != made.height;
  if (!stale_ && !resized) {
    return size;
  }
  gpuNoteActivity("rebuilding the swapchain");
  if (gpuCheck("vkDeviceWaitIdle (swapchain rebuild)", vkDeviceWaitIdle(gpu_->device)) !=
      VK_SUCCESS) {
    return std::nullopt;
  }
  if (auto created = create(); !created) {
    core::logError("{}", created.error().message);
    surfaceLost_ = ThisSwapchainPlatform.failedSwapchainLosesSurface;
    return std::nullopt;
  }
  return size;
}

std::optional<std::uint32_t> WindowSwapchain::acquire(VkSemaphore acquired,
                                                      platform::PixelSize size) {
  std::uint32_t imageIndex = 0;
  const VkResult result = vkAcquireNextImageKHR(gpu_->device, swapchain_.handle(), UINT64_MAX,
                                                acquired, VK_NULL_HANDLE, &imageIndex);
  if (isSwapchainTrouble(result)) {
    core::logWarning(messages::AcquireResult, static_cast<int>(result), size.width, size.height,
                     swapchain_.extent().width, swapchain_.extent().height);
  }
  const SwapchainResponse response = acquireResponse(result);
  respond(response, "vkAcquireNextImageKHR", result);
  if (response.skipFrame) {
    return std::nullopt;
  }
  return imageIndex;
}

void WindowSwapchain::present(std::uint32_t imageIndex) {
  VkSemaphore renderFinished = swapchain_.images().renderFinished(imageIndex);
  VkSwapchainKHR swapchain = swapchain_.handle();
  VkPresentInfoKHR present{};
  present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
  present.waitSemaphoreCount = 1;
  present.pWaitSemaphores = &renderFinished;
  present.swapchainCount = 1;
  present.pSwapchains = &swapchain;
  present.pImageIndices = &imageIndex;
  const VkResult presented = vkQueuePresentKHR(gpu_->queue, &present);
  if (isSwapchainTrouble(presented)) {
    core::logWarning(messages::PresentResult, static_cast<int>(presented));
  }
  respond(presentResponse(presented), "vkQueuePresentKHR (frame)", presented);
}

void WindowSwapchain::setVsync(bool vsync) {
  if (vsync_ != vsync) {
    vsync_ = vsync;
    stale_ = true;
  }
}

bool WindowSwapchain::recreateSurface() {
  swapchain_.release();
  if (gpu_->surface != VK_NULL_HANDLE) {
    vkb::destroy_surface(gpu_->instance, gpu_->surface);
    gpu_->surface = VK_NULL_HANDLE;
  }
  if (!createWindowSurface(*window_, gpu_->instance, gpu_->surface)) {
    gpu_->surface = VK_NULL_HANDLE;
    return false;
  }
  surfaceLost_ = false;
  stale_ = true;
  core::logInfo(messages::SurfaceRemade);
  return true;
}

void WindowSwapchain::respond(const SwapchainResponse& response, std::string_view call,
                              VkResult result) {
  if (response.reportFailure) {
    gpuCheck(call, result);
  }
  stale_ = stale_ || response.stale;
  surfaceLost_ = surfaceLost_ || response.surfaceLost;
}

} // namespace dwe::rhi
