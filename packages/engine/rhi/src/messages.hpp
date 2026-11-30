#pragma once

#include <string_view>

// The log and error messages of rhi, as std::format templates in the order of their placeholders.
namespace dwe::rhi::messages {

// The swapchain (swapchain/).
inline constexpr std::string_view SwapchainMade = "swapchain {}x{}, {} images, {}";
inline constexpr std::string_view SwapchainRemadeFromNothing =
    "swapchain: the old one is destroyed first (VkResult {})";
inline constexpr std::string_view SwapchainRequest =
    "swapchain request {}x{}: surface current {}x{} (min {}x{}, max {}x{}), "
    "transform {:#x} of {:#x}";
inline constexpr std::string_view CannotCreateSwapchain =
    "could not create the swapchain: {} (VkResult {})";
inline constexpr std::string_view SwapchainAtWindowSize =
    "swapchain: the surface says {}x{}, the window is {}x{}: made at the window's size";
inline constexpr std::string_view CannotCreateRenderFinished =
    "could not create the render-finished semaphore";
inline constexpr std::string_view AcquireResult =
    "swapchain: acquire gave VkResult {} (window {}x{}, swapchain {}x{})";
inline constexpr std::string_view PresentResult = "swapchain: present gave VkResult {}";
inline constexpr std::string_view SurfaceRemade = "the window's surface was made again";

} // namespace dwe::rhi::messages
