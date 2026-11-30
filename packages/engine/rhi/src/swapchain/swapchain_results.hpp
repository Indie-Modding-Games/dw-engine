#pragma once

#include <vulkan/vulkan.h>

#include "swapchain_response.hpp"

namespace dwe::rhi {

[[nodiscard]] SwapchainResponse acquireResponse(VkResult result);
[[nodiscard]] SwapchainResponse presentResponse(VkResult result);

// Neither a success nor SUBOPTIMAL, which still gives a usable image.
[[nodiscard]] bool isSwapchainTrouble(VkResult result);

} // namespace dwe::rhi
