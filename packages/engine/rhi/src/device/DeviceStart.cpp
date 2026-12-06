#include "device/DeviceStart.hpp"

#include <CoreLog.hpp>

#include <vk_mem_alloc.h>

#include <cstdint>
#include <format>
#include <string>
#include <utility>

#include "device/VulkanSupportQuery.hpp"
#include "device/WindowSurface.hpp"
#include "renderer_requirements.hpp"

namespace dwe::rhi {
namespace {

using Step = std::expected<void, DeviceStartError>;

std::unexpected<DeviceStartError> failed(std::string message) {
  return std::unexpected{DeviceStartError{{.message = std::move(message)}, std::nullopt}};
}

std::unexpected<DeviceStartError> failedAt(StartStage stage, std::int32_t result,
                                           std::string detail, std::string message) {
  return std::unexpected{DeviceStartError{
      {.message = std::move(message)},
      StartFailure{.stage = stage, .result = result, .message = std::move(detail)}}};
}

// The loader's version and whether the instance asks for Vulkan 1.4.
struct InstanceVersion {
  std::uint32_t loader = VK_API_VERSION_1_0;
  bool vulkan14 = false;
};

void enableValidation(vkb::InstanceBuilder& builder, bool available, GpuContext& gpu,
                      const std::shared_ptr<ValidationLog>& validation) {
  // Builds without the validation feature, and players' machines, may lack the layer: run without
  // it.
  if (!available) {
    core::logWarning("vulkan: validation layer requested but not installed, running without it");
    return;
  }
  gpu.validation = validation;
  builder.enable_validation_layers(true)
      .set_debug_callback(&ValidationLog::receive)
      .set_debug_callback_user_data_pointer(validation.get());
}

std::expected<InstanceVersion, DeviceStartError>
createInstance(GpuContext& gpu, const DeviceDesc& desc,
               const std::shared_ptr<ValidationLog>& validation) {
  const auto extensions = windowInstanceExtensions();
  if (!extensions) {
    return failedAt(StartStage::Instance, 0, windowSystemError(),
                    std::format("Vulkan is not available: {}", windowSystemError()));
  }
  const auto system = vkb::SystemInfo::get_system_info(vulkanEntry());
  InstanceVersion version;
  version.loader = system ? system->instance_api_version : VK_API_VERSION_1_0;
  version.vulkan14 = wantsVulkan14(version.loader, desc.compatibleMode, desc.forceVulkan13);
  vkb::InstanceBuilder builder{vulkanEntry()};
  builder.set_app_name("dwe").set_engine_name("dwe").require_api_version(
      instanceVersionFor(desc.compatibleMode, version.vulkan14));
  for (const char* extension : *extensions) {
    builder.enable_extension(extension);
  }
  if (desc.validation) {
    enableValidation(builder, system && system->validation_layers_available, gpu, validation);
  }
  auto instance = builder.build();
  if (!instance) {
    return failedAt(
        StartStage::Instance, static_cast<std::int32_t>(instance.vk_result()),
        instance.error().message(),
        std::format("could not create the Vulkan instance: {}", instance.error().message()));
  }
  gpu.instance = instance.value();
  return version;
}

Step createSurface(GpuContext& gpu, const platform::Window& window) {
  if (!createWindowSurface(window, gpu.instance, gpu.surface)) {
    return failedAt(StartStage::Surface, 0, windowSystemError(),
                    std::format("could not create the window surface: {}", windowSystemError()));
  }
  return {};
}

Step selectGpu(GpuContext& gpu, const DeviceDesc& desc) {
  vkb::PhysicalDeviceSelector selector{gpu.instance};
  requireRendererFeatures(selector, desc.compatibleMode);
  auto physicalDevice = selector.set_surface(gpu.surface).select();
  if (!physicalDevice) {
    return failedAt(StartStage::SelectGpu, static_cast<std::int32_t>(physicalDevice.vk_result()),
                    physicalDevice.error().message(),
                    std::format("no GPU supports the renderer's Vulkan floor ({}) with this "
                                "window: {}",
                                desc.compatibleMode ? "Vulkan 1.2 + extensions" : "Vulkan 1.3",
                                physicalDevice.error().message()));
  }
  gpu.physicalDevice = physicalDevice.value();
  core::logInfo("GPU: {}", gpu.physicalDevice.name);
  return {};
}

void enableDiagnostics(GpuContext& gpu) {
  gpu.diagnostics.bufferMarkers =
      gpu.physicalDevice.enable_extension_if_present(VK_AMD_BUFFER_MARKER_EXTENSION_NAME);
  if (gpu.physicalDevice.is_extension_present(VK_EXT_DEVICE_FAULT_EXTENSION_NAME)) {
    VkPhysicalDeviceFaultFeaturesEXT fault{};
    fault.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FAULT_FEATURES_EXT;
    fault.deviceFault = VK_TRUE;
    gpu.diagnostics.deviceFault =
        gpu.physicalDevice.enable_extension_features_if_present(fault) &&
        gpu.physicalDevice.enable_extension_if_present(VK_EXT_DEVICE_FAULT_EXTENSION_NAME);
  }
}

Step createLogicalDevice(GpuContext& gpu) {
  VkPhysicalDeviceVulkan14Features features14{};
  features14.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES;
  features14.hostImageCopy = gpu.vulkan.hostImageCopy ? VK_TRUE : VK_FALSE;
  vkb::DeviceBuilder builder{gpu.physicalDevice};
  if (gpu.vulkan.path == VulkanPath::Core14) {
    builder.add_pNext(&features14);
  }
  auto device = builder.build();
  if (!device) {
    return failedAt(
        StartStage::Device, static_cast<std::int32_t>(device.vk_result()), device.error().message(),
        std::format("could not create the Vulkan device: {}", device.error().message()));
  }
  gpu.device = device.value();
  auto queue = gpu.device.get_queue(vkb::QueueType::graphics);
  auto queueFamily = gpu.device.get_queue_index(vkb::QueueType::graphics);
  if (!queue || !queueFamily) {
    return failed("the GPU has no graphics queue");
  }
  gpu.queue = queue.value();
  gpu.queueFamily = queueFamily.value();
  return {};
}

Step loadEntryPoints(DeviceState& state) {
  GpuContext& gpu = state.gpu;
  if (gpu.vulkan.path == VulkanPath::Compatible12) {
    const auto calls = loadExtensionSync2(gpu.device);
    if (!calls) {
      return failed("the GPU lists dynamic rendering and synchronization2 but has no entry "
                    "points for them");
    }
    gpu.calls = *calls;
  }
  if (gpu.vulkan.hostImageCopy) {
    gpu.vulkan.hostImageCopy = state.hostCopies.load(gpu.physicalDevice, gpu.device);
  }
  return {};
}

Step createAllocator(GpuContext& gpu) {
  VkBool32 canPresent = VK_FALSE;
  vkGetPhysicalDeviceSurfaceSupportKHR(gpu.physicalDevice, gpu.queueFamily, gpu.surface,
                                       &canPresent);
  if (canPresent == VK_FALSE) {
    return failed("the graphics queue cannot present to the window");
  }
  VmaAllocatorCreateInfo allocatorInfo{};
  allocatorInfo.flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT;
  allocatorInfo.vulkanApiVersion = apiVersionOf(gpu.vulkan.path);
  allocatorInfo.instance = gpu.instance;
  allocatorInfo.physicalDevice = gpu.physicalDevice;
  allocatorInfo.device = gpu.device;
  if (vmaCreateAllocator(&allocatorInfo, &gpu.allocator) != VK_SUCCESS) {
    return failed("could not create the GPU memory allocator");
  }
  return {};
}

Step createFrames(DeviceState& state, const DeviceDesc& desc) {
  if (auto created = state.swapchain.create(); !created) {
    return failed(created.error().message);
  }
  if (auto created = state.frames.create(state.gpu.device, state.gpu.queueFamily); !created) {
    return failed(created.error().message);
  }
  state.pipelineCache.create(state.gpu.physicalDevice, state.gpu.device, desc.pipelineCacheFile);
  return {};
}

// The GPU, its path and its device, once the instance and the surface are there.
Step startGpu(DeviceState& state, const DeviceDesc& desc, InstanceVersion version,
              std::optional<VulkanPath>& reached) {
  GpuContext& gpu = state.gpu;
  if (auto selected = selectGpu(gpu, desc); !selected) {
    return selected;
  }
  enableDiagnostics(gpu);
  const VulkanSupport support = querySupport(gpu.physicalDevice, version.loader, version.vulkan14);
  gpu.vulkan = chooseVulkanPath(support, desc.compatibleMode, desc.forceVulkan13);
  reached = gpu.vulkan.path;
  if (auto created = createLogicalDevice(gpu); !created) {
    return created;
  }
  if (auto loaded = loadEntryPoints(state); !loaded) {
    return loaded;
  }
  logVulkanPath(gpu.vulkan, support, desc);
  return createAllocator(gpu);
}

} // namespace

std::expected<std::unique_ptr<DeviceState>, DeviceStartError>
startDevice(const platform::Window& window, const DeviceDesc& desc,
            const std::shared_ptr<ValidationLog>& validation, std::optional<VulkanPath>& reached) {
  auto state = std::make_unique<DeviceState>(window, desc.vsync);
  const auto version = createInstance(state->gpu, desc, validation);
  if (!version) {
    return std::unexpected{version.error()};
  }
  Step started = createSurface(state->gpu, window);
  if (started) {
    started = startGpu(*state, desc, *version, reached);
  }
  if (started) {
    started = createFrames(*state, desc);
  }
  if (!started) {
    return std::unexpected{started.error()};
  }
  return state;
}

} // namespace dwe::rhi
