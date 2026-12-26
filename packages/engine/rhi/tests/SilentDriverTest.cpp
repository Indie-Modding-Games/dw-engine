#include <SystemCheck.hpp>

#include <doctest/doctest.h>
#include <vulkan/vulkan.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <utility>

using namespace dwe::rhi;

namespace {

// The Vulkan of this test program, in place of the computer's. It lists two GPUs of Vulkan 1.3. The
// first one's driver does not know the structures of dynamic rendering and synchronization2 and, as
// the specification asks, leaves them as they came; the second one has both, in Vulkan 1.3 only.
struct Driver {
  std::string_view name;
  bool knowsNewFeatures;
  bool listsExtensions;
};

constexpr std::array Drivers{
    Driver{.name = "Silent GPU", .knowsNewFeatures = false, .listsExtensions = true},
    Driver{.name = "Whole GPU", .knowsNewFeatures = true, .listsExtensions = false}};

template <typename Handle>
Handle handleOf(const Driver& driver) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast): Vulkan's handles are not const.
  return reinterpret_cast<Handle>(const_cast<Driver*>(&driver));
}

const Driver& driverOf(VkPhysicalDevice device) {
  return *reinterpret_cast<const Driver*>(device);
}

template <typename Type>
VkResult answer(std::span<const Type> all, std::uint32_t* count, Type* out) {
  if (out == nullptr) {
    *count = static_cast<std::uint32_t>(all.size());
    return VK_SUCCESS;
  }
  *count = std::min(*count, static_cast<std::uint32_t>(all.size()));
  std::ranges::copy(all.first(*count), out);
  return VK_SUCCESS;
}

VkExtensionProperties extension(std::string_view name) {
  VkExtensionProperties properties{};
  std::ranges::copy(name, std::begin(properties.extensionName));
  properties.specVersion = 1;
  return properties;
}

template <typename Structure>
void fill(void* structure, VkBool32 Structure::* first, VkBool32 Structure::* last) {
  auto& features = *static_cast<Structure*>(structure);
  std::fill(&(features.*first), &(features.*last) + 1, VK_TRUE);
}

void fillKnown(const Driver& driver, VkBaseOutStructure* structure) {
  if (structure->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES) {
    fill(structure, &VkPhysicalDeviceVulkan12Features::samplerMirrorClampToEdge,
         &VkPhysicalDeviceVulkan12Features::subgroupBroadcastDynamicId);
  }
  if (structure->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES &&
      driver.knowsNewFeatures) {
    fill(structure, &VkPhysicalDeviceVulkan13Features::robustImageAccess,
         &VkPhysicalDeviceVulkan13Features::maintenance4);
  }
}

} // namespace

// NOLINTBEGIN(readability-inconsistent-declaration-parameter-name): names of ours, not Vulkan's.
extern "C" {

VKAPI_ATTR VkResult VKAPI_CALL vkEnumerateInstanceVersion(std::uint32_t* version) {
  *version = VK_API_VERSION_1_3;
  return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL vkEnumerateInstanceExtensionProperties(const char* /*layer*/,
                                                                      std::uint32_t* count,
                                                                      VkExtensionProperties* out) {
  const std::array all{extension("VK_KHR_surface"),         extension("VK_KHR_xcb_surface"),
                       extension("VK_KHR_xlib_surface"),    extension("VK_KHR_wayland_surface"),
                       extension("VK_KHR_win32_surface"),   extension("VK_EXT_metal_surface"),
                       extension("VK_KHR_android_surface"), extension("VK_KHR_display")};
  return answer(std::span<const VkExtensionProperties>{all}, count, out);
}

VKAPI_ATTR VkResult VKAPI_CALL vkEnumerateInstanceLayerProperties(std::uint32_t* count,
                                                                  VkLayerProperties* out) {
  return answer(std::span<const VkLayerProperties>{}, count, out);
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreateInstance(const VkInstanceCreateInfo* /*info*/,
                                                const VkAllocationCallbacks* /*allocator*/,
                                                VkInstance* instance) {
  *instance = handleOf<VkInstance>(Drivers.front());
  return VK_SUCCESS;
}

VKAPI_ATTR void VKAPI_CALL vkDestroyInstance(VkInstance /*instance*/,
                                             const VkAllocationCallbacks* /*allocator*/) {}

VKAPI_ATTR VkResult VKAPI_CALL vkEnumeratePhysicalDevices(VkInstance /*instance*/,
                                                          std::uint32_t* count,
                                                          VkPhysicalDevice* out) {
  const std::array all{handleOf<VkPhysicalDevice>(Drivers.front()),
                       handleOf<VkPhysicalDevice>(Drivers.back())};
  return answer(std::span<const VkPhysicalDevice>{all}, count, out);
}

VKAPI_ATTR void VKAPI_CALL vkGetPhysicalDeviceProperties(VkPhysicalDevice device,
                                                         VkPhysicalDeviceProperties* properties) {
  *properties = {};
  properties->apiVersion = VK_API_VERSION_1_3;
  properties->deviceType = VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU;
  std::ranges::copy(driverOf(device).name, std::begin(properties->deviceName));
}

VKAPI_ATTR void VKAPI_CALL vkGetPhysicalDeviceProperties2(VkPhysicalDevice device,
                                                          VkPhysicalDeviceProperties2* properties) {
  vkGetPhysicalDeviceProperties(device, &properties->properties);
}

VKAPI_ATTR void VKAPI_CALL vkGetPhysicalDeviceFeatures(VkPhysicalDevice /*device*/,
                                                       VkPhysicalDeviceFeatures* features) {
  fill(features, &VkPhysicalDeviceFeatures::robustBufferAccess,
       &VkPhysicalDeviceFeatures::inheritedQueries);
}

VKAPI_ATTR void VKAPI_CALL vkGetPhysicalDeviceFeatures2(VkPhysicalDevice device,
                                                        VkPhysicalDeviceFeatures2* features) {
  vkGetPhysicalDeviceFeatures(device, &features->features);
  for (auto* next = static_cast<VkBaseOutStructure*>(features->pNext); next != nullptr;
       next = next->pNext) {
    fillKnown(driverOf(device), next);
  }
}

VKAPI_ATTR void VKAPI_CALL vkGetPhysicalDeviceQueueFamilyProperties(VkPhysicalDevice /*device*/,
                                                                    std::uint32_t* count,
                                                                    VkQueueFamilyProperties* out) {
  VkQueueFamilyProperties family{};
  family.queueFlags = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT | VK_QUEUE_TRANSFER_BIT;
  family.queueCount = 1;
  const std::array all{family};
  answer(std::span<const VkQueueFamilyProperties>{all}, count, out);
}

VKAPI_ATTR void VKAPI_CALL vkGetPhysicalDeviceMemoryProperties(
    VkPhysicalDevice /*device*/, VkPhysicalDeviceMemoryProperties* memory) {
  *memory = {};
}

VKAPI_ATTR VkResult VKAPI_CALL vkEnumerateDeviceExtensionProperties(VkPhysicalDevice device,
                                                                    const char* /*layer*/,
                                                                    std::uint32_t* count,
                                                                    VkExtensionProperties* out) {
  const std::array all{extension("VK_KHR_swapchain"), extension("VK_KHR_dynamic_rendering"),
                       extension("VK_KHR_synchronization2")};
  return answer(
      std::span<const VkExtensionProperties>{all}.first(driverOf(device).listsExtensions ? 3 : 1),
      count, out);
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance /*instance*/,
                                                               const char* name) {
  const auto entry = [](std::string_view of, auto* function) {
    return std::pair{of, reinterpret_cast<PFN_vkVoidFunction>(function)};
  };
  const std::array entries{
      entry("vkEnumerateInstanceVersion", &vkEnumerateInstanceVersion),
      entry("vkEnumerateInstanceExtensionProperties", &vkEnumerateInstanceExtensionProperties),
      entry("vkEnumerateInstanceLayerProperties", &vkEnumerateInstanceLayerProperties),
      entry("vkCreateInstance", &vkCreateInstance),
      entry("vkDestroyInstance", &vkDestroyInstance),
      entry("vkEnumeratePhysicalDevices", &vkEnumeratePhysicalDevices),
      entry("vkGetPhysicalDeviceProperties", &vkGetPhysicalDeviceProperties),
      entry("vkGetPhysicalDeviceFeatures", &vkGetPhysicalDeviceFeatures),
      entry("vkGetPhysicalDeviceFeatures2", &vkGetPhysicalDeviceFeatures2),
      entry("vkGetPhysicalDeviceQueueFamilyProperties", &vkGetPhysicalDeviceQueueFamilyProperties),
      entry("vkGetPhysicalDeviceMemoryProperties", &vkGetPhysicalDeviceMemoryProperties),
      entry("vkEnumerateDeviceExtensionProperties", &vkEnumerateDeviceExtensionProperties),
  };
  const auto* const found = std::ranges::find(entries, std::string_view{name},
                                              [](const auto& each) { return each.first; });
  return found == entries.end() ? nullptr : found->second;
}

} // extern "C"
// NOLINTEND(readability-inconsistent-declaration-parameter-name)

TEST_CASE("the GPU chosen is one whose driver answers for every feature") {
  const SystemCheck check = checkSystem();
  CHECK(check.result == SystemCheckResult::Ok);
  CHECK_FALSE(check.compatible);
  CHECK(check.gpu.value_or(GpuInfo{}).name == "Whole GPU");
}

TEST_CASE("a feature the driver says nothing about is a missing one") {
  const SystemCheck check = checkSystem(true);
  CHECK(check.result == SystemCheckResult::Unsuitable);
}
