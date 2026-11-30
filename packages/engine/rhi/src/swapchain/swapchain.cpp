#include "swapchain.hpp"

#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>
#include <dwe/rhi/gpu_report.hpp>

#include <cstdint>

#include "../messages.hpp"
#include "swapchain_platform.hpp"

namespace dwe::rhi {
namespace {

// UNORM rather than SRGB, because the debug UI writes colors that are already in sRGB.
constexpr VkSurfaceFormatKHR SwapchainFormat{.format = VK_FORMAT_B8G8R8A8_UNORM,
                                             .colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR};
// Some drivers offer no BGRA format; the renderer handles both.
constexpr VkSurfaceFormatKHR FallbackSwapchainFormat{
    .format = VK_FORMAT_R8G8B8A8_UNORM, .colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR};
constexpr std::uint32_t SwapchainLayers = 1;

const char* presentModeName(VkPresentModeKHR mode) {
  switch (mode) {
  case VK_PRESENT_MODE_FIFO_KHR:
    return "fifo (vsync)";
  case VK_PRESENT_MODE_MAILBOX_KHR:
    return "mailbox";
  case VK_PRESENT_MODE_IMMEDIATE_KHR:
    return "immediate";
  default:
    return "other present mode";
  }
}

VkExtent2D extentOf(platform::PixelSize size) {
  return {.width = static_cast<std::uint32_t>(size.width),
          .height = static_cast<std::uint32_t>(size.height)};
}

vkb::SwapchainBuilder configuredBuilder(const SwapchainConfig& config, VkImageUsageFlags usage) {
  vkb::SwapchainBuilder builder{*config.device, config.surface};
  if (ThisSwapchainPlatform.identityPreTransform) {
    builder.set_pre_transform_flags(VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR);
  }
  const VkExtent2D extent = extentOf(config.size);
  builder.set_desired_format(SwapchainFormat)
      .add_fallback_format(FallbackSwapchainFormat)
      .set_desired_present_mode(config.vsync ? VK_PRESENT_MODE_FIFO_KHR
                                             : VK_PRESENT_MODE_MAILBOX_KHR)
      // Without vsync, a driver without mailbox (common on X11) presents at once, tearing,
      // rather than waiting.
      .add_fallback_present_mode(config.vsync ? VK_PRESENT_MODE_FIFO_KHR
                                              : VK_PRESENT_MODE_IMMEDIATE_KHR)
      .add_fallback_present_mode(VK_PRESENT_MODE_FIFO_KHR)
      .set_desired_extent(extent.width, extent.height)
      .set_image_usage_flags(usage);
  return builder;
}

void logCapabilities(platform::PixelSize size, const VkSurfaceCapabilitiesKHR& capabilities) {
  core::logWarning(messages::SwapchainRequest, size.width, size.height,
                   capabilities.currentExtent.width, capabilities.currentExtent.height,
                   capabilities.minImageExtent.width, capabilities.minImageExtent.height,
                   capabilities.maxImageExtent.width, capabilities.maxImageExtent.height,
                   static_cast<unsigned>(capabilities.currentTransform),
                   static_cast<unsigned>(capabilities.supportedTransforms));
}

} // namespace

core::Result<void> Swapchain::create(const SwapchainConfig& config) {
  device_ = config.device->device;
  // NOLINTNEXTLINE(bugprone-invalid-enum-default-initialization): Vulkan fills it in.
  VkSurfaceCapabilitiesKHR capabilities{};
  vkGetPhysicalDeviceSurfaceCapabilitiesKHR(config.device->physical_device, config.surface,
                                            &capabilities);
  // Screenshots of scripted runs copy the presented image; every desktop driver allows it, but it
  // is optional.
  copyable_ = (capabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0;
  VkImageUsageFlags usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
  if (copyable_) {
    usage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
  }
  auto built = build(config, usage, capabilities);
  if (!built) {
    return std::unexpected{built.error()};
  }
  fitToWindow(*built, config, capabilities);

  drop();
  swapchain_ = *built;
  images_ = swapchain_.get_images().value();
  views_ = swapchain_.get_image_views().value();
  if (auto created = createRenderFinished(); !created) {
    return created;
  }
  windowSize_ = config.size;
  core::logInfo(messages::SwapchainMade, swapchain_.extent.width, swapchain_.extent.height,
                images_.size(), presentModeName(swapchain_.present_mode));
  return {};
}

core::Result<vkb::Swapchain> Swapchain::build(const SwapchainConfig& config,
                                              VkImageUsageFlags usage,
                                              const VkSurfaceCapabilitiesKHR& capabilities) {
  auto built = configuredBuilder(config, usage).set_old_swapchain(swapchain_).build();
  if (!built && swapchain_.swapchain != VK_NULL_HANDLE) {
    // The old swapchain may still hold the window (Android: VK_ERROR_NATIVE_WINDOW_IN_USE_KHR).
    core::logWarning(messages::SwapchainRemadeFromNothing, static_cast<int>(built.vk_result()));
    release();
    built = configuredBuilder(config, usage).build();
  }
  if (!built) {
    logCapabilities(config.size, capabilities);
    return core::fail(core::formatMessage(messages::CannotCreateSwapchain, built.error().message(),
                                          static_cast<int>(built.vk_result())));
  }
  return *built;
}

void Swapchain::fitToWindow(vkb::Swapchain& made, const SwapchainConfig& config,
                            const VkSurfaceCapabilitiesKHR& capabilities) const {
  // The surface may report the panel's orientation while the compositor turns the image.
  const VkExtent2D window = extentOf(config.size);
  const bool differs = made.extent.width != window.width || made.extent.height != window.height;
  const bool fits = window.width <= capabilities.maxImageExtent.width &&
                    window.height <= capabilities.maxImageExtent.height;
  if (!ThisSwapchainPlatform.windowSizedImages || config.size.width <= 0 ||
      config.size.height <= 0 || !differs || !fits) {
    return;
  }
  const VkSwapchainCreateInfoKHR info{.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
                                      .pNext = nullptr,
                                      .flags = 0,
                                      .surface = config.surface,
                                      .minImageCount = made.requested_min_image_count,
                                      .imageFormat = made.image_format,
                                      .imageColorSpace = made.color_space,
                                      .imageExtent = window,
                                      .imageArrayLayers = SwapchainLayers,
                                      .imageUsage = made.image_usage_flags,
                                      .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
                                      .queueFamilyIndexCount = 0,
                                      .pQueueFamilyIndices = nullptr,
                                      .preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR,
                                      .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
                                      .presentMode = made.present_mode,
                                      .clipped = VK_TRUE,
                                      .oldSwapchain = made.swapchain};
  VkSwapchainKHR resized = VK_NULL_HANDLE;
  if (vkCreateSwapchainKHR(device_, &info, nullptr, &resized) == VK_SUCCESS) {
    core::logInfo(messages::SwapchainAtWindowSize, made.extent.width, made.extent.height,
                  config.size.width, config.size.height);
    vkb::destroy_swapchain(made);
    made.swapchain = resized;
    made.extent = info.imageExtent;
  }
}

core::Result<void> Swapchain::createRenderFinished() {
  destroyRenderFinished();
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

void Swapchain::destroyRenderFinished() {
  for (VkSemaphore semaphore : renderFinished_) {
    vkDestroySemaphore(device_, semaphore, nullptr);
  }
  renderFinished_.clear();
}

void Swapchain::release() {
  vkDeviceWaitIdle(device_);
  drop();
}

void Swapchain::destroy() {
  destroyRenderFinished();
  drop();
}

void Swapchain::drop() {
  if (!views_.empty()) {
    swapchain_.destroy_image_views(views_);
    views_.clear();
  }
  vkb::destroy_swapchain(swapchain_);
  swapchain_ = vkb::Swapchain{};
  images_.clear();
}

} // namespace dwe::rhi
