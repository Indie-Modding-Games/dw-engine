#include <CoreAssert.hpp>
#include <CoreLog.hpp>
#include <RhiDevice.hpp>
#include <RhiGpuReport.hpp>
#include <RhiValidationLog.hpp>
#include <VulkanCalls.hpp>

#include <vk_mem_alloc.h>

#include <array>
#include <cstdint>
#include <format>
#include <optional>
#include <utility>

#include "device/DeviceStart.hpp"
#include "device/DeviceState.hpp"

namespace dwe::rhi {

std::expected<std::unique_ptr<Device>, DeviceStartError>
Device::create(const platform::Window& window, const DeviceDesc& desc) {
  // One log for every attempt: the messages of a failed one count too.
  const auto validation = desc.validation ? std::make_shared<ValidationLog>() : nullptr;
  VulkanAttempt attempt{.compatibleMode = desc.compatibleMode, .forceVulkan13 = desc.forceVulkan13};
  std::optional<StartFailure> lastStart;
  while (true) {
    DeviceDesc tried = desc;
    tried.compatibleMode = attempt.compatibleMode;
    tried.forceVulkan13 = attempt.forceVulkan13;
    std::optional<VulkanPath> reached;
    auto started = startDevice(window, tried, validation, reached);
    if (started) {
      std::unique_ptr<Device> device{new Device{std::move(*started)}};
      gpuReportDevice(*device, device->state_->gpu.diagnostics);
      return device;
    }
    if (started.error().start) {
      lastStart = started.error().start;
    }
    const std::optional<VulkanAttempt> next = nextVulkanAttempt(attempt, reached);
    if (!next) {
      return std::unexpected{DeviceStartError{{.message = started.error().message}, lastStart}};
    }
    core::logWarning("vulkan: {}; trying {}", started.error().message,
                     next->compatibleMode ? "the Vulkan 1.2 compatible mode"
                                          : "the Vulkan 1.3 path");
    attempt = *next;
  }
}

Device::Device(std::unique_ptr<DeviceState> state) : state_{std::move(state)} {}

Device::~Device() = default;

std::optional<Frame> Device::beginFrame() {
  DeviceState& state = *state_;
  if (gpuDeviceLost() || !state.frames.waitForCurrent()) {
    return std::nullopt;
  }
  // A fence also covers everything submitted before it, so every frame up to this slot's is done.
  state.retired.destroyUpTo(state.frames.current().submittedFrame);
  const auto size = state.swapchain.prepare();
  if (!size) {
    return std::nullopt;
  }
  const auto imageIndex = state.swapchain.acquire(state.frames.current().imageAcquired, *size);
  if (!imageIndex) {
    return std::nullopt;
  }
  const Swapchain& swapchain = state.swapchain.swapchain();
  const Frame frame{.commands = state.frames.beginRecording(),
                    .image = swapchain.images().image(*imageIndex),
                    .view = swapchain.images().view(*imageIndex),
                    .extent = swapchain.extent(),
                    .imageIndex = *imageIndex,
                    .slot = state.frames.currentIndex()};
  transitionImage(state.gpu.calls, frame.commands, frame.image, VK_IMAGE_ASPECT_COLOR_BIT,
                  VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                  VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_NONE,
                  VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                  VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
  return frame;
}

void Device::beginRendering(const Frame& frame, ClearColor clear) {
  DWE_ASSERT(frame.commands == state_->frames.current().commands);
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
  state_->gpu.calls.beginRendering(frame.commands, &rendering);
}

void Device::endRendering(const Frame& frame) {
  DWE_ASSERT(frame.commands == state_->frames.current().commands);
  state_->gpu.calls.endRendering(frame.commands);
}

void Device::endFrame(const Frame& frame) {
  DeviceState& state = *state_;
  gpuNoteActivity(std::format("presenting frame {}", state.frames.submittedFrames() + 1));
  transitionImage(state.gpu.calls, frame.commands, frame.image, VK_IMAGE_ASPECT_COLOR_BIT,
                  VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                  VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                  VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                  VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_NONE);
  gpuMarker(frame.commands, GpuWork::Frame);
  gpuCheck("vkEndCommandBuffer", vkEndCommandBuffer(frame.commands));
  state.frames.submit(state.gpu.calls, state.gpu.queue, frame,
                      state.swapchain.swapchain().images().renderFinished(frame.imageIndex));
  state.swapchain.present(frame.imageIndex);
  state.frames.advance();
}

void Device::destroyLater(std::function<void()> destroy) {
  // The frame being recorded, or the next one if none is, may still draw with what the caller
  // released.
  state_->retired.retire(state_->frames.submittedFrames() + 1, std::move(destroy));
}

void Device::waitIdle() {
  if (!gpuDeviceLost()) {
    gpuCheck("vkDeviceWaitIdle", vkDeviceWaitIdle(state_->gpu.device));
  }
  state_->retired.destroyUpTo(state_->frames.submittedFrames() + 1);
}

bool Device::lost() const {
  return gpuDeviceLost();
}

NativeHandles Device::nativeHandles() const {
  const GpuContext& gpu = state_->gpu;
  const Swapchain& swapchain = state_->swapchain.swapchain();
  return NativeHandles{
      .instance = gpu.instance,
      .physicalDevice = gpu.physicalDevice,
      .device = gpu.device,
      .queueFamily = gpu.queueFamily,
      .queue = gpu.queue,
      .swapchainFormat = swapchain.format(),
      .imageCount = static_cast<std::uint32_t>(swapchain.images().count()),
      .apiVersion = apiVersionOf(gpu.vulkan.path),
  };
}

void Device::setVsync(bool vsync) {
  state_->swapchain.setVsync(vsync);
}

bool Device::vsync() const {
  return state_->swapchain.vsync();
}

std::shared_ptr<const ValidationLog> Device::validation() const {
  const GpuContext& gpu = state_->gpu;
  if (gpu.instance.debug_messenger == VK_NULL_HANDLE) {
    return nullptr;
  }
  return gpu.validation;
}

DeviceState& Device::state() const {
  return *state_;
}

bool supportsBc7(const Device& device) {
  const VkPhysicalDevice physicalDevice = device.nativeHandles().physicalDevice;
  for (const VkFormat format : {VK_FORMAT_BC7_UNORM_BLOCK, VK_FORMAT_BC7_SRGB_BLOCK}) {
    VkFormatProperties properties{};
    vkGetPhysicalDeviceFormatProperties(physicalDevice, format, &properties);
    if ((properties.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) == 0) {
      return false;
    }
  }
  return true;
}

VulkanPath vulkanPath(const Device& device) {
  return device.state().gpu.vulkan.path;
}

void savePipelineCache(Device& device) {
  device.state().pipelineCache.save();
}

std::uint64_t allocatedBytes(const Device& device) {
  const VmaAllocator allocator = device.state().gpu.allocator;
  const VkPhysicalDeviceMemoryProperties* memory = nullptr;
  vmaGetMemoryProperties(allocator, &memory);
  std::array<VmaBudget, VK_MAX_MEMORY_HEAPS> budgets{};
  vmaGetHeapBudgets(allocator, budgets.data());
  std::uint64_t bytes = 0;
  for (std::uint32_t heap = 0; heap < memory->memoryHeapCount; ++heap) {
    bytes += budgets.at(heap).statistics.allocationBytes;
  }
  return bytes;
}

} // namespace dwe::rhi

#ifdef __has_feature
#if __has_feature(address_sanitizer)
// vk-bootstrap is a C++ library from vcpkg built without AddressSanitizer. Its copies of libc++
// templates, such as std::vector<std::string> growth, can win over the project's instrumented ones
// at link time; mixing the two leaves the container annotations out of step and AddressSanitizer
// reports container overflows that are not there. Container-overflow detection is therefore off in
// executables that link the device, which are the only ones that link vk-bootstrap; everything else
// keeps it (apps/docs/architecture/render.md). ASAN_OPTIONS still overrides this.
// NOLINTNEXTLINE(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp,readability-identifier-naming,misc-use-internal-linkage)
extern "C" const char* __asan_default_options() {
  return "detect_container_overflow=0";
}
#endif
#endif
