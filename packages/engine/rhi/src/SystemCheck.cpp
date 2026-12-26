#include <RhiDevice.hpp>
#include <RhiGpuDiagnosis.hpp>
#include <SystemCheck.hpp>
#include <VulkanPath.hpp>

#include <VkBootstrap.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <iterator>
#include <string_view>
#include <vector>

#include "RequiredFeatures.hpp"
#include "VulkanCalls.hpp"
#include "diagnosis/ReadDevice.hpp"
#include "renderer_requirements.hpp"

namespace dwe::rhi {

void requireRendererFeatures(vkb::PhysicalDeviceSelector& selector, bool compatibleMode) {
  VkPhysicalDeviceVulkan12Features features12{};
  features12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
  requireAll(RequiredVulkan12Features, features12);
  VkPhysicalDeviceFeatures features{};
  requireAll(RequiredCoreFeatures, features);

  if (compatibleMode) {
    // Dynamic rendering and synchronization2 asked as their extensions' features, on a Vulkan 1.2
    // device. Requiring the extension also checks the feature, so a card selected this way really
    // has both and vkCmdBeginRendering works.
    VkPhysicalDeviceDynamicRenderingFeatures dynamicRendering{};
    dynamicRendering.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES;
    dynamicRendering.dynamicRendering = VK_TRUE;
    VkPhysicalDeviceSynchronization2Features synchronization2{};
    synchronization2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SYNCHRONIZATION_2_FEATURES;
    synchronization2.synchronization2 = VK_TRUE;
    // The selector keeps copies of the feature structures.
    selector.set_minimum_version(1, 2)
        .set_required_features(features)
        .set_required_features_12(features12)
        .add_required_extension(VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME)
        .add_required_extension(VK_KHR_SYNCHRONIZATION_2_EXTENSION_NAME)
        .add_required_extension_features(dynamicRendering)
        .add_required_extension_features(synchronization2);
    return;
  }

  VkPhysicalDeviceVulkan13Features features13{};
  features13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
  features13.dynamicRendering = VK_TRUE;
  features13.synchronization2 = VK_TRUE;
  // The selector keeps copies of the feature structures.
  selector.set_minimum_version(1, 3)
      .set_required_features(features)
      .set_required_features_12(features12)
      .set_required_features_13(features13);
}

vkb::Result<vkb::PhysicalDevice> selectRendererGpu(vkb::PhysicalDeviceSelector& selector,
                                                   bool compatibleMode) {
  requireRendererFeatures(selector, compatibleMode);
  const auto accepted = selector.select_devices();
  if (!accepted) {
    return accepted.full_error();
  }
  std::vector<std::string> reasons;
  for (const vkb::PhysicalDevice& device : accepted.value()) {
    const DeviceFacts facts =
        readDevice(device.physical_device, instanceVersionFor(compatibleMode, false));
    const std::vector<std::string> missing =
        compatibleMode ? missingForCompatible12(facts) : missingForCore13(facts);
    if (missing.empty()) {
      return device;
    }
    for (const std::string& name : missing) {
      reasons.push_back(std::format("{} does not say it has {}", device.name, name));
    }
  }
  return {vkb::PhysicalDeviceError::no_suitable_device, reasons};
}

namespace {

GpuKind kindOf(VkPhysicalDeviceType type) {
  switch (type) {
  case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
    return GpuKind::Discrete;
  case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
    return GpuKind::Integrated;
  case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
    return GpuKind::Virtual;
  case VK_PHYSICAL_DEVICE_TYPE_CPU:
    return GpuKind::Software;
  default:
    return GpuKind::Other;
  }
}

// A Vulkan fixed-size text field, up to its terminating zero.
template <std::size_t Size>
// NOLINTNEXTLINE(cppcoreguidelines-avoid-c-arrays,modernize-avoid-c-arrays): Vulkan's fields are C arrays.
std::string_view checkFixedText(const char (&text)[Size]) {
  return {std::begin(text), std::ranges::find(text, '\0')};
}

} // namespace

GpuInfo describeGpu(VkPhysicalDevice device) {
  // NOLINTNEXTLINE(bugprone-invalid-enum-default-initialization): Vulkan fills it in.
  VkPhysicalDeviceProperties properties{};
  vkGetPhysicalDeviceProperties(device, &properties);
  GpuInfo info{.name = std::string{checkFixedText(properties.deviceName)},
               .vendorId = properties.vendorID,
               .kind = kindOf(properties.deviceType),
               .apiVersion = properties.apiVersion,
               .driver = std::format("{:#x}", properties.driverVersion)};
  // The driver's own name and version are core from Vulkan 1.2 on.
  if (VK_API_VERSION_MINOR(properties.apiVersion) >= 2 ||
      VK_API_VERSION_MAJOR(properties.apiVersion) > 1) {
    // NOLINTNEXTLINE(bugprone-invalid-enum-default-initialization): Vulkan fills it in.
    VkPhysicalDeviceDriverProperties driver{};
    driver.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES;
    VkPhysicalDeviceProperties2 properties2{};
    properties2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
    properties2.pNext = &driver;
    vkGetPhysicalDeviceProperties2(device, &properties2);
    const std::string_view name = checkFixedText(driver.driverName);
    const std::string_view version = checkFixedText(driver.driverInfo);
    if (name.empty() || version.empty()) {
      info.driver = name.empty() ? std::string{version} : std::string{name};
    } else {
      info.driver = std::format("{} {}", name, version);
    }
    if (info.driver.empty()) {
      info.driver = std::format("{:#x}", properties.driverVersion);
    }
  }
  return info;
}

GpuInfo deviceGpu(const Device& device) {
  return describeGpu(device.nativeHandles().physicalDevice);
}

namespace {

// The listed GPU whose vendor the player should look at when none fits: a real GPU before a
// virtual or a software one.
std::optional<GpuInfo> bestListed(VkInstance instance) {
  std::uint32_t count = 0;
  if (vkEnumeratePhysicalDevices(instance, &count, nullptr) != VK_SUCCESS || count == 0) {
    return std::nullopt;
  }
  std::vector<VkPhysicalDevice> devices(count);
  vkEnumeratePhysicalDevices(instance, &count, devices.data());
  devices.resize(count);
  std::vector<GpuInfo> listed;
  listed.reserve(devices.size());
  for (VkPhysicalDevice device : devices) {
    listed.push_back(describeGpu(device));
  }
  constexpr std::array Order{GpuKind::Discrete, GpuKind::Integrated, GpuKind::Virtual,
                             GpuKind::Other, GpuKind::Software};
  const auto rank = [&](const GpuInfo& gpu) {
    return std::ranges::find(Order, gpu.kind) - Order.begin();
  };
  return *std::ranges::min_element(listed, {}, rank);
}

std::uint32_t countDevices(VkInstance instance) {
  std::uint32_t count = 0;
  return vkEnumeratePhysicalDevices(instance, &count, nullptr) == VK_SUCCESS ? count : 0;
}

std::string_view resultName(SystemCheckResult result) {
  switch (result) {
  case SystemCheckResult::Ok:
    return "ok";
  case SystemCheckResult::NoVulkan:
    return "no-vulkan";
  case SystemCheckResult::NoDevice:
    return "no-device";
  case SystemCheckResult::Unsuitable:
    return "unsuitable";
  }
  return "no-vulkan";
}

// One line: line breaks of a driver's or Vulkan's text become spaces.
std::string oneLine(std::string_view text) {
  std::string line{text};
  std::ranges::replace(line, '\n', ' ');
  std::ranges::replace(line, '\r', ' ');
  return line;
}

} // namespace

std::string_view gpuKindName(GpuKind kind) {
  switch (kind) {
  case GpuKind::Discrete:
    return "discrete";
  case GpuKind::Integrated:
    return "integrated";
  case GpuKind::Virtual:
    return "virtual";
  case GpuKind::Software:
    return "software";
  case GpuKind::Other:
    return "other";
  }
  return "other";
}

namespace {

SystemCheck checkFloor(bool compatibleMode) {
  SystemCheck check;
  check.compatible = compatibleMode;
  // Not headless: the builder asks for the window-system extensions a window will need. The
  // linked loader's vkGetInstanceProcAddr (vulkanEntry), as for the game's own instance.
  auto instance = vkb::InstanceBuilder{vulkanEntry()}
                      .set_app_name("dwe")
                      .set_engine_name("dwe")
                      .require_api_version(instanceVersionFor(compatibleMode, false))
                      .build();
  if (!instance) {
    check.result = SystemCheckResult::NoVulkan;
    check.detail = instance.error().message();
    return check;
  }
  check.deviceCount = countDevices(instance->instance);
  if (check.deviceCount == 0) {
    check.result = SystemCheckResult::NoDevice;
    check.detail = "Vulkan lists no GPU";
    vkb::destroy_instance(instance.value());
    return check;
  }
  vkb::PhysicalDeviceSelector selector{instance.value()};
  // No window: the surface is checked when the game opens one.
  selector.defer_surface_initialization();
  auto selected = selectRendererGpu(selector, compatibleMode);
  if (selected) {
    check.result = SystemCheckResult::Ok;
    check.gpu = describeGpu(selected->physical_device);
  } else {
    check.result = SystemCheckResult::Unsuitable;
    check.detail = selected.error().message();
    check.gpu = bestListed(instance->instance);
  }
  vkb::destroy_instance(instance.value());
  return check;
}

} // namespace

namespace {

SystemCheck checkFloors(bool compatibleMode) {
  SystemCheck check = checkFloor(compatibleMode);
  const bool retry =
      check.result == SystemCheckResult::Unsuitable || check.result == SystemCheckResult::NoVulkan;
  if (compatibleMode || !retry) {
    return check;
  }
  SystemCheck compatible = checkFloor(true);
  if (compatible.result != SystemCheckResult::Ok) {
    return check;
  }
  compatible.detail = check.detail;
  return compatible;
}

} // namespace

SystemCheck checkSystem(bool compatibleMode) {
  SystemCheck check = checkFloors(compatibleMode);
  const SystemFacts facts = gatherSystemFacts();
  check.diagnosis = diagnosisJson(facts, diagnose(facts));
  return check;
}

std::string formatSystemCheck(const SystemCheck& check) {
  std::string text = "dwe-check-system 1\n";
  text += std::format("result={}\ndetail={}\ndevices={}\nfloor={}\n", resultName(check.result),
                      oneLine(check.detail), check.deviceCount, check.compatible ? "1.2" : "1.3");
  if (check.gpu) {
    const GpuInfo& gpu = *check.gpu;
    text += std::format("gpu={}\nvendor={:#06x}\nkind={}\napi={}.{}.{}\ndriver={}\n",
                        oneLine(gpu.name), gpu.vendorId, gpuKindName(gpu.kind),
                        VK_API_VERSION_MAJOR(gpu.apiVersion), VK_API_VERSION_MINOR(gpu.apiVersion),
                        VK_API_VERSION_PATCH(gpu.apiVersion), oneLine(gpu.driver));
  }
  if (!check.diagnosis.empty()) {
    text += std::format("diagnosis={}\n", oneLine(check.diagnosis));
  }
  return text;
}

} // namespace dwe::rhi
