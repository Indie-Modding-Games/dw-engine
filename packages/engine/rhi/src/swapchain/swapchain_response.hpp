#pragma once

namespace dwe::rhi {

// What a VkResult of vkAcquireNextImageKHR or vkQueuePresentKHR asks of the device.
struct SwapchainResponse {
  bool skipFrame = false;
  bool stale = false;
  bool surfaceLost = false;
  // Goes through gpuCheck, which logs it with the GPU report.
  bool reportFailure = false;
};

} // namespace dwe::rhi
