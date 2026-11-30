#include <dwe/core/assert.hpp>
#include <dwe/core/log.hpp>
#include <dwe/rhi/device.hpp>
#include <dwe/rhi/gpu_diagnosis.hpp>
#include <dwe/rhi/gpu_report.hpp>

#include <SDL3/SDL_vulkan.h>
#include <VkBootstrap.h>
#include <vk_mem_alloc.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <deque>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "renderer_requirements.hpp"
#include "transition.hpp"
#include "vulkan_calls.hpp"

namespace dwe::rhi {
namespace {

// Android answers SUBOPTIMAL to every frame of a swapchain whose pre-transform is not the surface's
// (the phone is held sideways and the compositor turns the image), and creating it again changes
// nothing: only a resize recreates it. Android also takes the window's surface away while the app
// is in the background, and a swapchain made then fails: the surface is made again. A desktop
// window keeps its surface, and a failed swapchain is only tried again.
#ifdef __ANDROID__
constexpr bool SuboptimalIsStale = false;
constexpr bool FailedSwapchainLosesSurface = true;
#else
constexpr bool SuboptimalIsStale = true;
constexpr bool FailedSwapchainLosesSurface = false;
#endif

// UNORM rather than SRGB, because the debug UI writes colors that are already in sRGB.
constexpr VkSurfaceFormatKHR SwapchainFormat{.format = VK_FORMAT_B8G8R8A8_UNORM,
                                             .colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR};

// The warnings and errors the validation layer reported, for every device of the process (the
// callback has no device): scripted runs fail when it is not zero.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): the layer's callback has no user data to reach.
std::atomic<std::uint64_t> validationMessages{0};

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

VkBool32 VKAPI_PTR logValidationMessage(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
                                        VkDebugUtilsMessageTypeFlagsEXT /*types*/,
                                        const VkDebugUtilsMessengerCallbackDataEXT* data,
                                        void* /*user*/) {
  if ((severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0) {
    validationMessages.fetch_add(1, std::memory_order_relaxed);
    core::logError("vulkan: {}", data->pMessage);
  } else if ((severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) != 0) {
    validationMessages.fetch_add(1, std::memory_order_relaxed);
    core::logWarning("vulkan: {}", data->pMessage);
  } else {
    core::logDebug("vulkan: {}", data->pMessage);
  }
  return VK_FALSE;
}

std::string versionText(std::uint32_t version) {
  return std::format("{}.{}.{}", VK_API_VERSION_MAJOR(version), VK_API_VERSION_MINOR(version),
                     VK_API_VERSION_PATCH(version));
}

VulkanSupport querySupport(VkPhysicalDevice physicalDevice, std::uint32_t instanceVersion,
                           bool instance14) {
  // NOLINTNEXTLINE(bugprone-invalid-enum-default-initialization): Vulkan fills it in.
  VkPhysicalDeviceProperties properties{};
  vkGetPhysicalDeviceProperties(physicalDevice, &properties);
  VulkanSupport support{.instanceVersion = instanceVersion,
                        .deviceVersion = properties.apiVersion,
                        .hostImageCopy = false,
                        .hostCopyToShaderRead = false};
  if (!instance14 || !versionAtLeast(properties.apiVersion, 1, 4)) {
    return support;
  }
  VkPhysicalDeviceVulkan14Features features14{};
  features14.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES;
  VkPhysicalDeviceFeatures2 features{};
  features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
  features.pNext = &features14;
  vkGetPhysicalDeviceFeatures2(physicalDevice, &features);
  support.hostImageCopy = features14.hostImageCopy == VK_TRUE;
  if (!support.hostImageCopy) {
    return support;
  }
  VkPhysicalDeviceHostImageCopyProperties hostCopy{};
  hostCopy.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_HOST_IMAGE_COPY_PROPERTIES;
  VkPhysicalDeviceProperties2 properties2{};
  properties2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
  properties2.pNext = &hostCopy;
  vkGetPhysicalDeviceProperties2(physicalDevice, &properties2);
  std::vector<VkImageLayout> dstLayouts(hostCopy.copyDstLayoutCount);
  hostCopy.copySrcLayoutCount = 0;
  hostCopy.pCopyDstLayouts = dstLayouts.data();
  vkGetPhysicalDeviceProperties2(physicalDevice, &properties2);
  dstLayouts.resize(hostCopy.copyDstLayoutCount);
  support.hostCopyToShaderRead =
      std::ranges::find(dstLayouts, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) != dstLayouts.end();
  return support;
}

void logVulkanPath(const VulkanChoice& choice, const VulkanSupport& support,
                   const DeviceDesc& desc) {
  std::string why;
  if (desc.compatibleMode) {
    why = "compatible mode, the extensions of 1.3";
  } else if (desc.forceVulkan13) {
    why = "1.4 turned off by --vulkan13";
  } else if (choice.path == VulkanPath::Core14) {
    why = choice.hostImageCopy ? "host image copy on" : "host image copy off";
  } else {
    why = "the driver or loader is older than 1.4";
  }
  core::logInfo("vulkan: {} path ({}; device {}, loader {})", vulkanPathName(choice.path), why,
                versionText(support.deviceVersion), versionText(support.instanceVersion));
}

struct FrameSlot {
  VkCommandPool pool = VK_NULL_HANDLE;
  VkCommandBuffer commands = VK_NULL_HANDLE;
  VkSemaphore imageAcquired = VK_NULL_HANDLE;
  VkFence finished = VK_NULL_HANDLE;
  // The number of the frame last submitted from this slot, which its fence waits for.
  std::uint64_t submittedFrame = 0;
};

// Something released while the GPU may still use it, and the number of the last frame that may.
struct Retired {
  std::uint64_t lastFrame;
  std::function<void()> destroy;
};

} // namespace

void transitionImage(VkCommandBuffer commands, VkImage image, VkImageLayout from, VkImageLayout to,
                     VkPipelineStageFlags2 srcStage, VkAccessFlags2 srcAccess,
                     VkPipelineStageFlags2 dstStage, VkAccessFlags2 dstAccess) {
  VkImageMemoryBarrier2 barrier{};
  barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
  barrier.srcStageMask = srcStage;
  barrier.srcAccessMask = srcAccess;
  barrier.dstStageMask = dstStage;
  barrier.dstAccessMask = dstAccess;
  barrier.oldLayout = from;
  barrier.newLayout = to;
  barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  barrier.image = image;
  barrier.subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                              .baseMipLevel = 0,
                              .levelCount = VK_REMAINING_MIP_LEVELS,
                              .baseArrayLayer = 0,
                              .layerCount = 1};

  VkDependencyInfo dependency{};
  dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
  dependency.imageMemoryBarrierCount = 1;
  dependency.pImageMemoryBarriers = &barrier;
  sync2().pipelineBarrier2(commands, &dependency);
}

struct Device::Impl {
  const platform::Window* window = nullptr;
  bool vsync = true;
  // The validation layer was requested and is installed.
  bool validation = false;

  vkb::Instance instance;
  VkSurfaceKHR surface = VK_NULL_HANDLE;
  vkb::PhysicalDevice physicalDevice;
  vkb::Device device;
  VulkanChoice vulkan;
  HostImageCopy hostCopy{.transitionLayout = nullptr, .copyToImage = nullptr};
  VkQueue queue = VK_NULL_HANDLE;
  std::uint32_t queueFamily = 0;
  VmaAllocator allocator = VK_NULL_HANDLE;

  vkb::Swapchain swapchain;
  std::vector<VkImage> images;
  std::vector<VkImageView> views;
  // One per swapchain image: presentation waits on the semaphore of the image it presents.
  std::vector<VkSemaphore> renderFinished;
  bool swapchainStale = false;
  // The window's surface is gone (Android takes it away when the app goes to the background and
  // gives the window a new one when it comes back): the frames are skipped until the surface is
  // made again.
  bool surfaceLost = false;
  // Whether the swapchain images can be copied from (FrameCapture).
  bool swapchainCopyable = false;
  // The window size the swapchain was made for. The swapchain's own extent can differ (the surface
  // may clamp it), so comparing against it could rebuild the swapchain on every frame.
  platform::PixelSize swapchainWindowSize{.width = 0, .height = 0};

  std::array<FrameSlot, FramesInFlight> frames{};
  std::size_t frameIndex = 0;
  // Frames are numbered from 1 in the order they are submitted.
  std::uint64_t submittedFrames = 0;
  // Ordered by lastFrame, which never decreases.
  std::deque<Retired> retired;
  // The device uses the extension entry points of synchronization2 and dynamic rendering
  // (vulkan_calls.hpp), put back to the core ones when it is destroyed.
  bool extensionCalls = false;
  VkPipelineCache pipelineCache = VK_NULL_HANDLE;
  std::filesystem::path pipelineCacheFile;
  std::size_t pipelineCacheSaved = 0;

  void createPipelineCache();
  void savePipelineCache();

  core::Result<void> createSwapchain();
  void destroySwapchainViews();
  // Drops the swapchain and the surface and makes the surface again from the window. False while
  // the window has none to give (the app is in the background).
  bool recreateSurface();
  core::Result<void> createFrames();
  // Runs what was retired for the frames up to completedFrame, which the GPU has finished.
  void destroyRetired(std::uint64_t completedFrame);

  Impl() = default;
  Impl(const Impl&) = delete;
  Impl& operator=(const Impl&) = delete;
  Impl(Impl&&) = delete;
  Impl& operator=(Impl&&) = delete;
  ~Impl();
};

core::Result<void> Device::Impl::createSwapchain() {
  const platform::PixelSize size = window->pixelSize();
  // NOLINTNEXTLINE(bugprone-invalid-enum-default-initialization): Vulkan fills it in.
  VkSurfaceCapabilitiesKHR capabilities{};
  vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, surface, &capabilities);
  // Screenshots of scripted runs copy the presented image; every desktop driver allows it, but it
  // is optional.
  swapchainCopyable = (capabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0;
  VkImageUsageFlags usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
  if (swapchainCopyable) {
    usage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
  }
  vkb::SwapchainBuilder builder{device, surface};
#ifdef __ANDROID__
  // vk-bootstrap takes the surface's current transform, which on a phone held sideways is a 90°
  // turn that the program is then expected to draw already turned. The renderer draws upright, so
  // the compositor does the turning.
  builder.set_pre_transform_flags(VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR);
#endif
  const auto configure = [&](vkb::SwapchainBuilder& chain) -> vkb::SwapchainBuilder& {
    return chain
        .set_desired_format(SwapchainFormat)
        // Some drivers offer no BGRA format; the renderer handles both.
        .add_fallback_format(
            {.format = VK_FORMAT_R8G8B8A8_UNORM, .colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR})
        .set_desired_present_mode(vsync ? VK_PRESENT_MODE_FIFO_KHR : VK_PRESENT_MODE_MAILBOX_KHR)
        // Without vsync, a driver without mailbox (common on X11) presents at once, tearing,
        // rather than waiting.
        .add_fallback_present_mode(vsync ? VK_PRESENT_MODE_FIFO_KHR : VK_PRESENT_MODE_IMMEDIATE_KHR)
        .add_fallback_present_mode(VK_PRESENT_MODE_FIFO_KHR)
        .set_desired_extent(static_cast<std::uint32_t>(size.width),
                            static_cast<std::uint32_t>(size.height))
        .set_image_usage_flags(usage);
  };
  auto built = configure(builder).set_old_swapchain(swapchain).build();
  if (!built && swapchain.swapchain != VK_NULL_HANDLE) {
    // The window may still be held by the old swapchain (Android:
    // VK_ERROR_NATIVE_WINDOW_IN_USE_KHR, which would repeat on every frame): letting it go first
    // frees the window for a swapchain made from nothing.
    core::logWarning("swapchain: the old one is destroyed first (VkResult {})",
                     static_cast<int>(built.vk_result()));
    vkDeviceWaitIdle(device);
    destroySwapchainViews();
    vkb::destroy_swapchain(swapchain);
    swapchain = vkb::Swapchain{};
    images.clear();
    vkb::SwapchainBuilder fresh{device, surface};
#ifdef __ANDROID__
    fresh.set_pre_transform_flags(VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR);
#endif
    built = configure(fresh).build();
  }
  if (!built) {
    core::logWarning(
        "swapchain request {}x{}: surface current {}x{} (min {}x{}, max {}x{}), transform {:#x} of {:#x}",
        size.width, size.height, capabilities.currentExtent.width,
        capabilities.currentExtent.height, capabilities.minImageExtent.width,
        capabilities.minImageExtent.height, capabilities.maxImageExtent.width,
        capabilities.maxImageExtent.height, static_cast<unsigned>(capabilities.currentTransform),
        static_cast<unsigned>(capabilities.supportedTransforms));
    return core::fail(std::format("could not create the swapchain: {} (VkResult {})",
                                  built.error().message(), static_cast<int>(built.vk_result())));
  }

#ifdef __ANDROID__
  // The surface reports its extent in the panel's own orientation, so a phone held sideways (or a
  // folded foldable used as a landscape phone) got a portrait swapchain that the compositor turned
  // and stretched. The compositor does the turning (identity pre-transform), so the images must be
  // the window's size, not the surface's.
  if (vkb::Swapchain& made = built.value();
      size.width > 0 && size.height > 0 &&
      (made.extent.width != static_cast<std::uint32_t>(size.width) ||
       made.extent.height != static_cast<std::uint32_t>(size.height)) &&
      static_cast<std::uint32_t>(size.width) <= capabilities.maxImageExtent.width &&
      static_cast<std::uint32_t>(size.height) <= capabilities.maxImageExtent.height) {
    const VkSwapchainCreateInfoKHR info{.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
                                        .pNext = nullptr,
                                        .flags = 0,
                                        .surface = surface,
                                        .minImageCount = made.requested_min_image_count,
                                        .imageFormat = made.image_format,
                                        .imageColorSpace = made.color_space,
                                        .imageExtent = {static_cast<std::uint32_t>(size.width),
                                                        static_cast<std::uint32_t>(size.height)},
                                        .imageArrayLayers = 1,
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
    if (vkCreateSwapchainKHR(device, &info, nullptr, &resized) == VK_SUCCESS) {
      core::logInfo(
          "swapchain: the surface says {}x{}, the window is {}x{}: made at the window's size",
          made.extent.width, made.extent.height, size.width, size.height);
      vkb::destroy_swapchain(made);
      made.swapchain = resized;
      made.extent = info.imageExtent;
    }
  }
#endif
  destroySwapchainViews();
  vkb::destroy_swapchain(swapchain);
  swapchain = built.value();
  images = swapchain.get_images().value();
  views = swapchain.get_image_views().value();

  for (VkSemaphore semaphore : renderFinished) {
    vkDestroySemaphore(device, semaphore, nullptr);
  }
  renderFinished.assign(images.size(), VK_NULL_HANDLE);
  VkSemaphoreCreateInfo semaphoreInfo{
      .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, .pNext = nullptr, .flags = 0};
  for (VkSemaphore& semaphore : renderFinished) {
    if (gpuCheck("vkCreateSemaphore (render finished)",
                 vkCreateSemaphore(device, &semaphoreInfo, nullptr, &semaphore)) != VK_SUCCESS) {
      return core::fail("could not create the render-finished semaphore");
    }
  }
  swapchainStale = false;
  swapchainWindowSize = size;
  core::logInfo("swapchain {}x{}, {} images, {}", swapchain.extent.width, swapchain.extent.height,
                images.size(), presentModeName(swapchain.present_mode));
  return {};
}

bool Device::Impl::recreateSurface() {
  vkDeviceWaitIdle(device);
  destroySwapchainViews();
  vkb::destroy_swapchain(swapchain);
  swapchain = vkb::Swapchain{};
  images.clear();
  if (surface != VK_NULL_HANDLE) {
    vkb::destroy_surface(instance, surface);
    surface = VK_NULL_HANDLE;
  }
  if (!SDL_Vulkan_CreateSurface(window->sdlWindow(), instance, nullptr, &surface)) {
    surface = VK_NULL_HANDLE;
    return false;
  }
  surfaceLost = false;
  swapchainStale = true;
  core::logInfo("the window's surface was made again");
  return true;
}

void Device::Impl::destroySwapchainViews() {
  if (!views.empty()) {
    swapchain.destroy_image_views(views);
    views.clear();
  }
}

core::Result<void> Device::Impl::createFrames() {
  for (FrameSlot& frame : frames) {
    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.queueFamilyIndex = queueFamily;
    if (vkCreateCommandPool(device, &poolInfo, nullptr, &frame.pool) != VK_SUCCESS) {
      return core::fail("could not create a command pool");
    }

    VkCommandBufferAllocateInfo allocateInfo{};
    allocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocateInfo.commandPool = frame.pool;
    allocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocateInfo.commandBufferCount = 1;
    vkAllocateCommandBuffers(device, &allocateInfo, &frame.commands);

    VkSemaphoreCreateInfo semaphoreInfo{
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, .pNext = nullptr, .flags = 0};
    if (gpuCheck("vkCreateSemaphore (image acquired)",
                 vkCreateSemaphore(device, &semaphoreInfo, nullptr, &frame.imageAcquired)) !=
        VK_SUCCESS) {
      return core::fail("could not create the acquire semaphore of a frame");
    }

    VkFenceCreateInfo fenceInfo{.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
                                .pNext = nullptr,
                                .flags = VK_FENCE_CREATE_SIGNALED_BIT};
    if (gpuCheck("vkCreateFence (frame finished)",
                 vkCreateFence(device, &fenceInfo, nullptr, &frame.finished)) != VK_SUCCESS) {
      return core::fail("could not create the finished fence of a frame");
    }
  }
  return {};
}

void Device::Impl::destroyRetired(std::uint64_t completedFrame) {
  while (!retired.empty() && retired.front().lastFrame <= completedFrame) {
    // Popped before running, so a destroy function may retire more.
    const std::function<void()> destroy = std::move(retired.front().destroy);
    retired.pop_front();
    destroy();
  }
}

void Device::Impl::createPipelineCache() {
  std::vector<char> data;
  if (!pipelineCacheFile.empty()) {
    std::ifstream file{pipelineCacheFile, std::ios::binary};
    data.assign(std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{});
  }
  VkPhysicalDeviceProperties properties{};
  vkGetPhysicalDeviceProperties(physicalDevice, &properties);
  VkPipelineCacheHeaderVersionOne header{};
  if (data.size() > sizeof(header)) {
    std::memcpy(&header, data.data(), sizeof(header));
  }
  const bool matches = data.size() > sizeof(header) && header.headerSize >= sizeof(header) &&
                       header.headerVersion == VK_PIPELINE_CACHE_HEADER_VERSION_ONE &&
                       header.vendorID == properties.vendorID &&
                       header.deviceID == properties.deviceID &&
                       std::ranges::equal(header.pipelineCacheUUID, properties.pipelineCacheUUID);
  if (!data.empty() && !matches) {
    core::logInfo("pipeline cache: {} is from another GPU or driver; starting a new one",
                  pipelineCacheFile.string());
    data.clear();
  }
  const VkPipelineCacheCreateInfo info{.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO,
                                       .pNext = nullptr,
                                       .flags = 0,
                                       .initialDataSize = data.size(),
                                       .pInitialData = data.empty() ? nullptr : data.data()};
  if (vkCreatePipelineCache(device, &info, nullptr, &pipelineCache) != VK_SUCCESS) {
    pipelineCache = VK_NULL_HANDLE;
    return;
  }
  pipelineCacheSaved = data.size();
  if (!data.empty()) {
    core::logInfo("pipeline cache: {} KiB from {}", data.size() / 1024, pipelineCacheFile.string());
  }
}

void Device::Impl::savePipelineCache() {
  if (pipelineCache == VK_NULL_HANDLE || pipelineCacheFile.empty() || gpuDeviceLost()) {
    return;
  }
  std::size_t size = 0;
  if (vkGetPipelineCacheData(device, pipelineCache, &size, nullptr) != VK_SUCCESS ||
      size <= pipelineCacheSaved) {
    return;
  }
  std::vector<char> data(size);
  if (vkGetPipelineCacheData(device, pipelineCache, &size, data.data()) != VK_SUCCESS) {
    return;
  }
  std::error_code error;
  std::filesystem::create_directories(pipelineCacheFile.parent_path(), error);
  std::filesystem::path partial = pipelineCacheFile;
  partial += ".partial";
  {
    std::ofstream file{partial, std::ios::binary | std::ios::trunc};
    file.write(data.data(), static_cast<std::streamsize>(size));
    if (!file) {
      return;
    }
  }
  std::filesystem::rename(partial, pipelineCacheFile, error);
  if (!error) {
    pipelineCacheSaved = size;
  }
}

Device::Impl::~Impl() {
  if (device.device != VK_NULL_HANDLE) {
    if (!gpuDeviceLost()) {
      vkDeviceWaitIdle(device);
    }
    destroyRetired(submittedFrames + 1);
    savePipelineCache();
    if (pipelineCache != VK_NULL_HANDLE) {
      vkDestroyPipelineCache(device, pipelineCache, nullptr);
    }
    gpuForgetDevice(device);
    vmaDestroyAllocator(allocator);
    for (FrameSlot& frame : frames) {
      vkDestroyFence(device, frame.finished, nullptr);
      vkDestroySemaphore(device, frame.imageAcquired, nullptr);
      vkDestroyCommandPool(device, frame.pool, nullptr);
    }
    for (VkSemaphore semaphore : renderFinished) {
      vkDestroySemaphore(device, semaphore, nullptr);
    }
    destroySwapchainViews();
    vkb::destroy_swapchain(swapchain);
    vkb::destroy_device(device);
  }
  if (extensionCalls) {
    useCoreSync2();
  }
  if (surface != VK_NULL_HANDLE) {
    vkb::destroy_surface(instance, surface);
  }
  if (instance.instance != VK_NULL_HANDLE) {
    vkb::destroy_instance(instance);
  }
}

core::Result<std::unique_ptr<Device>> Device::create(const platform::Window& window,
                                                     const DeviceDesc& desc) {
  VulkanAttempt attempt{.compatibleMode = desc.compatibleMode, .forceVulkan13 = desc.forceVulkan13};
  while (true) {
    DeviceDesc tried = desc;
    tried.compatibleMode = attempt.compatibleMode;
    tried.forceVulkan13 = attempt.forceVulkan13;
    std::optional<VulkanPath> reached;
    auto created = createOnce(window, tried, reached);
    if (created) {
      return created;
    }
    const std::optional<VulkanAttempt> next = nextVulkanAttempt(attempt, reached);
    if (!next) {
      return created;
    }
    core::logWarning("vulkan: {}; trying {}", created.error().message,
                     next->compatibleMode ? "the Vulkan 1.2 compatible mode"
                                          : "the Vulkan 1.3 path");
    attempt = *next;
  }
}

core::Result<std::unique_ptr<Device>> Device::createOnce(const platform::Window& window,
                                                         const DeviceDesc& desc,
                                                         std::optional<VulkanPath>& reached) {
  auto impl = std::make_unique<Impl>();
  impl->window = &window;
  impl->vsync = desc.vsync;

  Uint32 extensionCount = 0;
  const char* const* extensions = SDL_Vulkan_GetInstanceExtensions(&extensionCount);
  if (extensions == nullptr) {
    noteStartFailure({.stage = StartStage::Instance, .result = 0, .message = SDL_GetError()});
    return core::fail(std::format("Vulkan is not available: {}", SDL_GetError()));
  }

  const auto system = vkb::SystemInfo::get_system_info(vulkanEntry());
  const std::uint32_t loaderVersion = system ? system->instance_api_version : VK_API_VERSION_1_0;
  const bool instance14 = wantsVulkan14(loaderVersion, desc.compatibleMode, desc.forceVulkan13);
  vkb::InstanceBuilder instanceBuilder{vulkanEntry()};
  instanceBuilder.set_app_name("dwe").set_engine_name("dwe").require_api_version(
      instanceVersionFor(desc.compatibleMode, instance14));
  for (Uint32 i = 0; i < extensionCount; ++i) {
    instanceBuilder.enable_extension(extensions[i]);
  }
  if (desc.validation) {
    // Builds without the validation feature, and players' machines, may lack the layer: run without
    // it.
    impl->validation = system && system->validation_layers_available;
    if (impl->validation) {
      instanceBuilder.enable_validation_layers(true).set_debug_callback(logValidationMessage);
    } else {
      core::logWarning("vulkan: validation layer requested but not installed, running without it");
    }
  }
  auto instance = instanceBuilder.build();
  if (!instance) {
    noteStartFailure({.stage = StartStage::Instance,
                      .result = static_cast<std::int32_t>(instance.vk_result()),
                      .message = instance.error().message()});
    return core::fail(
        std::format("could not create the Vulkan instance: {}", instance.error().message()));
  }
  impl->instance = instance.value();

  if (!SDL_Vulkan_CreateSurface(window.sdlWindow(), impl->instance, nullptr, &impl->surface)) {
    noteStartFailure({.stage = StartStage::Surface, .result = 0, .message = SDL_GetError()});
    return core::fail(std::format("could not create the window surface: {}", SDL_GetError()));
  }

  vkb::PhysicalDeviceSelector selector{impl->instance};
  requireRendererFeatures(selector, desc.compatibleMode);
  auto physicalDevice = selector.set_surface(impl->surface).select();
  if (!physicalDevice) {
    noteStartFailure({.stage = StartStage::SelectGpu,
                      .result = static_cast<std::int32_t>(physicalDevice.vk_result()),
                      .message = physicalDevice.error().message()});
    return core::fail(std::format("no GPU supports the renderer's Vulkan floor ({}) with this "
                                  "window: {}",
                                  desc.compatibleMode ? "Vulkan 1.2 + extensions" : "Vulkan 1.3",
                                  physicalDevice.error().message()));
  }
  impl->physicalDevice = physicalDevice.value();
  core::logInfo("GPU: {}", impl->physicalDevice.name);

  GpuDiagnostics diagnostics;
  diagnostics.bufferMarkers =
      impl->physicalDevice.enable_extension_if_present(VK_AMD_BUFFER_MARKER_EXTENSION_NAME);
  if (impl->physicalDevice.is_extension_present(VK_EXT_DEVICE_FAULT_EXTENSION_NAME)) {
    VkPhysicalDeviceFaultFeaturesEXT fault{};
    fault.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FAULT_FEATURES_EXT;
    fault.deviceFault = VK_TRUE;
    diagnostics.deviceFault =
        impl->physicalDevice.enable_extension_features_if_present(fault) &&
        impl->physicalDevice.enable_extension_if_present(VK_EXT_DEVICE_FAULT_EXTENSION_NAME);
  }

  const VulkanSupport support = querySupport(impl->physicalDevice, loaderVersion, instance14);
  impl->vulkan = chooseVulkanPath(support, desc.compatibleMode, desc.forceVulkan13);
  reached = impl->vulkan.path;
  VkPhysicalDeviceVulkan14Features features14{};
  features14.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES;
  features14.hostImageCopy = impl->vulkan.hostImageCopy ? VK_TRUE : VK_FALSE;
  vkb::DeviceBuilder deviceBuilder{impl->physicalDevice};
  if (impl->vulkan.path == VulkanPath::Core14) {
    deviceBuilder.add_pNext(&features14);
  }
  auto device = deviceBuilder.build();
  if (!device) {
    noteStartFailure({.stage = StartStage::Device,
                      .result = static_cast<std::int32_t>(device.vk_result()),
                      .message = device.error().message()});
    return core::fail(
        std::format("could not create the Vulkan device: {}", device.error().message()));
  }
  impl->device = device.value();

  auto queue = impl->device.get_queue(vkb::QueueType::graphics);
  auto queueFamily = impl->device.get_queue_index(vkb::QueueType::graphics);
  if (!queue || !queueFamily) {
    return core::fail("the GPU has no graphics queue");
  }
  impl->queue = queue.value();
  impl->queueFamily = queueFamily.value();
  if (impl->vulkan.path == VulkanPath::Compatible12) {
    impl->extensionCalls = true;
    if (!useExtensionSync2(impl->device)) {
      return core::fail("the GPU lists dynamic rendering and synchronization2 but has no entry "
                        "points for them");
    }
  }
  if (impl->vulkan.hostImageCopy) {
    impl->hostCopy = {.transitionLayout = reinterpret_cast<PFN_vkTransitionImageLayout>(
                          vkGetDeviceProcAddr(impl->device, "vkTransitionImageLayout")),
                      .copyToImage = reinterpret_cast<PFN_vkCopyMemoryToImage>(
                          vkGetDeviceProcAddr(impl->device, "vkCopyMemoryToImage"))};
    impl->vulkan.hostImageCopy =
        impl->hostCopy.transitionLayout != nullptr && impl->hostCopy.copyToImage != nullptr;
  }
  logVulkanPath(impl->vulkan, support, desc);

  VkBool32 canPresent = VK_FALSE;
  vkGetPhysicalDeviceSurfaceSupportKHR(impl->physicalDevice, impl->queueFamily, impl->surface,
                                       &canPresent);
  if (canPresent == VK_FALSE) {
    return core::fail("the graphics queue cannot present to the window");
  }

  VmaAllocatorCreateInfo allocatorInfo{};
  allocatorInfo.flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT;
  allocatorInfo.vulkanApiVersion = apiVersionOf(impl->vulkan.path);
  allocatorInfo.instance = impl->instance;
  allocatorInfo.physicalDevice = impl->physicalDevice;
  allocatorInfo.device = impl->device;
  if (vmaCreateAllocator(&allocatorInfo, &impl->allocator) != VK_SUCCESS) {
    return core::fail("could not create the GPU memory allocator");
  }

  if (auto created = impl->createSwapchain(); !created) {
    return std::unexpected{created.error()};
  }
  if (auto created = impl->createFrames(); !created) {
    return std::unexpected{created.error()};
  }
  impl->pipelineCacheFile = desc.pipelineCacheFile;
  impl->createPipelineCache();
  auto newDevice = std::unique_ptr<Device>{new Device{std::move(impl)}};
  gpuReportDevice(*newDevice, diagnostics);
  return newDevice;
}

Device::Device(std::unique_ptr<Impl> impl) : impl_{std::move(impl)} {}

Device::~Device() = default;

VkPipelineCache Device::pipelineCache() const {
  return impl_->pipelineCache;
}

void Device::savePipelineCache() {
  impl_->savePipelineCache();
}

std::optional<Frame> Device::beginFrame() {
  Impl& impl = *impl_;
  FrameSlot& slot = impl.frames[impl.frameIndex];
  if (gpuDeviceLost()) {
    return std::nullopt;
  }
  if (gpuCheck("vkWaitForFences (previous frame)",
               vkWaitForFences(impl.device, 1, &slot.finished, VK_TRUE, UINT64_MAX)) !=
      VK_SUCCESS) {
    return std::nullopt;
  }
  // A fence also covers everything submitted before it, so every frame up to this slot's is done.
  impl.destroyRetired(slot.submittedFrame);

  if (impl.surfaceLost && !impl.recreateSurface()) {
    return std::nullopt;
  }
  const platform::PixelSize size = impl.window->pixelSize();
  if (size.width <= 0 || size.height <= 0) {
    return std::nullopt;
  }
  const bool resized = size.width != impl.swapchainWindowSize.width ||
                       size.height != impl.swapchainWindowSize.height;
  if (impl.swapchainStale || resized) {
    gpuNoteActivity("rebuilding the swapchain");
    if (gpuCheck("vkDeviceWaitIdle (swapchain rebuild)", vkDeviceWaitIdle(impl.device)) !=
        VK_SUCCESS) {
      return std::nullopt;
    }
    if (auto created = impl.createSwapchain(); !created) {
      core::logError("{}", created.error().message);
      impl.surfaceLost = FailedSwapchainLosesSurface;
      return std::nullopt;
    }
  }

  std::uint32_t imageIndex = 0;
  const VkResult acquired = vkAcquireNextImageKHR(impl.device, impl.swapchain, UINT64_MAX,
                                                  slot.imageAcquired, VK_NULL_HANDLE, &imageIndex);
  if (acquired != VK_SUCCESS && acquired != VK_SUBOPTIMAL_KHR) {
    core::logWarning("swapchain: acquire gave VkResult {} (window {}x{}, swapchain {}x{})",
                     static_cast<int>(acquired), size.width, size.height,
                     impl.swapchain.extent.width, impl.swapchain.extent.height);
  }
  if (acquired == VK_ERROR_OUT_OF_DATE_KHR) {
    impl.swapchainStale = true;
    return std::nullopt;
  }
  if (acquired == VK_ERROR_SURFACE_LOST_KHR) {
    impl.surfaceLost = true;
    return std::nullopt;
  }
  if (acquired == VK_SUBOPTIMAL_KHR) {
    // The image is usable: only a platform that can fix it by creating the swapchain again does so
    // (SuboptimalIsStale).
    impl.swapchainStale = impl.swapchainStale || SuboptimalIsStale;
  } else if (gpuCheck("vkAcquireNextImageKHR", acquired) != VK_SUCCESS) {
    impl.swapchainStale = true;
    return std::nullopt;
  }

  vkResetFences(impl.device, 1, &slot.finished);
  vkResetCommandPool(impl.device, slot.pool, 0);

  VkCommandBufferBeginInfo beginInfo{};
  beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
  beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  gpuCheck("vkBeginCommandBuffer", vkBeginCommandBuffer(slot.commands, &beginInfo));

  Frame frame{.commands = slot.commands,
              .image = impl.images[imageIndex],
              .view = impl.views[imageIndex],
              .extent = impl.swapchain.extent,
              .imageIndex = imageIndex,
              .slot = static_cast<std::uint32_t>(impl.frameIndex)};
  transitionImage(frame.commands, frame.image, VK_IMAGE_LAYOUT_UNDEFINED,
                  VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                  VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_NONE,
                  VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                  VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
  return frame;
}

void Device::beginRendering(const Frame& frame, ClearColor clear) {
  DWE_ASSERT(frame.commands == impl_->frames[impl_->frameIndex].commands);
  VkRenderingAttachmentInfo color{};
  color.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
  color.imageView = frame.view;
  color.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
  color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
  color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
  color.clearValue.color = {{clear.red, clear.green, clear.blue, clear.alpha}};

  VkRenderingInfo rendering{};
  rendering.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
  rendering.renderArea = {.offset = {.x = 0, .y = 0}, .extent = frame.extent};
  rendering.layerCount = 1;
  rendering.colorAttachmentCount = 1;
  rendering.pColorAttachments = &color;
  sync2().beginRendering(frame.commands, &rendering);
}

void Device::endRendering(const Frame& frame) {
  DWE_ASSERT(frame.commands == impl_->frames[impl_->frameIndex].commands);
  sync2().endRendering(frame.commands);
}

void Device::endFrame(const Frame& frame) {
  Impl& impl = *impl_;
  FrameSlot& slot = impl.frames[impl.frameIndex];

  gpuNoteActivity(std::format("presenting frame {}", impl.submittedFrames + 1));

  transitionImage(frame.commands, frame.image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                  VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                  VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                  VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_NONE);
  gpuMarker(frame.commands, GpuWork::Frame);
  gpuCheck("vkEndCommandBuffer", vkEndCommandBuffer(frame.commands));

  VkSemaphore renderFinished = impl.renderFinished[frame.imageIndex];

  VkSemaphoreSubmitInfo wait{};
  wait.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
  wait.semaphore = slot.imageAcquired;
  wait.stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;

  VkSemaphoreSubmitInfo signal{};
  signal.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
  signal.semaphore = renderFinished;
  signal.stageMask = VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT;

  VkCommandBufferSubmitInfo commands{};
  commands.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
  commands.commandBuffer = frame.commands;

  VkSubmitInfo2 submit{};
  submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
  submit.waitSemaphoreInfoCount = 1;
  submit.pWaitSemaphoreInfos = &wait;
  submit.commandBufferInfoCount = 1;
  submit.pCommandBufferInfos = &commands;
  submit.signalSemaphoreInfoCount = 1;
  submit.pSignalSemaphoreInfos = &signal;
  gpuCheck("vkQueueSubmit2 (frame)", sync2().queueSubmit2(impl.queue, 1, &submit, slot.finished));
  slot.submittedFrame = ++impl.submittedFrames;

  VkSwapchainKHR swapchain = impl.swapchain;
  VkPresentInfoKHR present{};
  present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
  present.waitSemaphoreCount = 1;
  present.pWaitSemaphores = &renderFinished;
  present.swapchainCount = 1;
  present.pSwapchains = &swapchain;
  present.pImageIndices = &frame.imageIndex;
  const VkResult presented = vkQueuePresentKHR(impl.queue, &present);
  if (presented != VK_SUCCESS && presented != VK_SUBOPTIMAL_KHR) {
    core::logWarning("swapchain: present gave VkResult {}", static_cast<int>(presented));
  }
  if (presented == VK_ERROR_OUT_OF_DATE_KHR ||
      (presented == VK_SUBOPTIMAL_KHR && SuboptimalIsStale)) {
    impl.swapchainStale = true;
  } else if (presented != VK_SUBOPTIMAL_KHR &&
             gpuCheck("vkQueuePresentKHR (frame)", presented) != VK_SUCCESS) {
    impl.swapchainStale = true;
  }
  if (presented == VK_ERROR_SURFACE_LOST_KHR) {
    impl.surfaceLost = true;
  }

  impl.frameIndex = (impl.frameIndex + 1) % FramesInFlight;
}

void Device::destroyLater(std::function<void()> destroy) {
  // The frame being recorded, or the next one if none is, may still draw with what the caller
  // released.
  impl_->retired.push_back(
      Retired{.lastFrame = impl_->submittedFrames + 1, .destroy = std::move(destroy)});
}

void Device::waitIdle() {
  if (!gpuDeviceLost()) {
    gpuCheck("vkDeviceWaitIdle", vkDeviceWaitIdle(impl_->device));
  }
  impl_->destroyRetired(impl_->submittedFrames + 1);
}

bool Device::lost() const {
  return gpuDeviceLost();
}

bool Device::supportsBc7() const {
  for (const VkFormat format : {VK_FORMAT_BC7_UNORM_BLOCK, VK_FORMAT_BC7_SRGB_BLOCK}) {
    VkFormatProperties properties{};
    vkGetPhysicalDeviceFormatProperties(impl_->physicalDevice, format, &properties);
    if ((properties.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) == 0) {
      return false;
    }
  }
  return true;
}

bool Device::validationEnabled() const {
  return impl_->validation && impl_->instance.debug_messenger != VK_NULL_HANDLE;
}

void Device::setVsync(bool vsync) {
  if (impl_->vsync != vsync) {
    impl_->vsync = vsync;
    impl_->swapchainStale = true;
  }
}

bool Device::vsync() const {
  return impl_->vsync;
}

std::uint64_t Device::validationMessageCount() {
  return validationMessages.load(std::memory_order_relaxed);
}

bool Device::canCaptureFrames() const {
  return impl_->swapchainCopyable;
}

VmaAllocator Device::allocator() const {
  return impl_->allocator;
}

std::uint64_t Device::allocatedBytes() const {
  const VkPhysicalDeviceMemoryProperties* memory = nullptr;
  vmaGetMemoryProperties(impl_->allocator, &memory);
  std::array<VmaBudget, VK_MAX_MEMORY_HEAPS> budgets{};
  vmaGetHeapBudgets(impl_->allocator, budgets.data());
  std::uint64_t bytes = 0;
  for (std::uint32_t heap = 0; heap < memory->memoryHeapCount; ++heap) {
    bytes += budgets.at(heap).statistics.allocationBytes;
  }
  return bytes;
}

NativeHandles Device::nativeHandles() const {
  const Impl& impl = *impl_;
  return NativeHandles{
      .instance = impl.instance,
      .physicalDevice = impl.physicalDevice,
      .device = impl.device,
      .queueFamily = impl.queueFamily,
      .queue = impl.queue,
      .swapchainFormat = impl.swapchain.image_format,
      .imageCount = static_cast<std::uint32_t>(impl.images.size()),
      .apiVersion = apiVersionOf(impl.vulkan.path),
  };
}

VulkanPath Device::vulkanPath() const {
  return impl_->vulkan.path;
}

std::optional<HostImageCopy> Device::hostImageCopy(VkFormat format, VkImageUsageFlags usage) const {
  if (!impl_->vulkan.hostImageCopy) {
    return std::nullopt;
  }
  // NOLINTNEXTLINE(bugprone-invalid-enum-default-initialization): Vulkan fills it in.
  VkFormatProperties3 features3{};
  features3.sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_3;
  VkFormatProperties2 features{};
  features.sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2;
  features.pNext = &features3;
  vkGetPhysicalDeviceFormatProperties2(impl_->physicalDevice, format, &features);
  const bool hostTransfer =
      (features3.optimalTilingFeatures & VK_FORMAT_FEATURE_2_HOST_IMAGE_TRANSFER_BIT) != 0;

  VkHostImageCopyDevicePerformanceQuery performance{};
  performance.sType = VK_STRUCTURE_TYPE_HOST_IMAGE_COPY_DEVICE_PERFORMANCE_QUERY;
  VkImageFormatProperties2 properties{};
  properties.sType = VK_STRUCTURE_TYPE_IMAGE_FORMAT_PROPERTIES_2;
  properties.pNext = &performance;
  VkPhysicalDeviceImageFormatInfo2 info{};
  info.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_FORMAT_INFO_2;
  info.format = format;
  info.type = VK_IMAGE_TYPE_2D;
  info.tiling = VK_IMAGE_TILING_OPTIMAL;
  info.usage = usage | VK_IMAGE_USAGE_HOST_TRANSFER_BIT;
  const bool supported =
      hostTransfer && vkGetPhysicalDeviceImageFormatProperties2(impl_->physicalDevice, &info,
                                                                &properties) == VK_SUCCESS;
  if (!hostCopyFormatUsable(hostTransfer, supported, performance.optimalDeviceAccess == VK_TRUE)) {
    return std::nullopt;
  }
  return impl_->hostCopy;
}

} // namespace dwe::rhi

#ifdef __has_feature
#if __has_feature(address_sanitizer)
// vk-bootstrap is a C++ library from vcpkg built without AddressSanitizer. Its copies of libc++
// templates, such as std::vector<std::string> growth, can win over the project's instrumented ones
// at link time; mixing the two leaves the container annotations out of step and AddressSanitizer
// reports container overflows that are not there. Container-overflow detection is therefore off in
// executables that link the device, which are the only ones that link vk-bootstrap; everything else
// keeps it (docs/architecture/render.md). ASAN_OPTIONS still overrides this.
// NOLINTNEXTLINE(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp,readability-identifier-naming,misc-use-internal-linkage)
extern "C" const char* __asan_default_options() {
  return "detect_container_overflow=0";
}
#endif
#endif
