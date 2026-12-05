#pragma once

#include <vulkan/vulkan.h>

#include <atomic>
#include <cstdint>

namespace dwe::rhi {

// What the validation layer reported to a device: it logs every message and counts the warnings
// and errors. Shared, so a scripted run can still read the count after the device is gone and
// judge its teardown too.
class ValidationLog {
public:
  // The layer's debug callback; `log` is the ValidationLog it was given as user data.
  static VkBool32 VKAPI_PTR receive(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
                                    VkDebugUtilsMessageTypeFlagsEXT types,
                                    const VkDebugUtilsMessengerCallbackDataEXT* data, void* log);

  // The warnings and errors so far.
  [[nodiscard]] std::uint64_t messages() const;

private:
  std::atomic<std::uint64_t> messages_{0};
};

} // namespace dwe::rhi
