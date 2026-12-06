#include <CoreLog.hpp>
#include <RhiValidationLog.hpp>

namespace dwe::rhi {

VkBool32 VKAPI_PTR ValidationLog::receive(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
                                          VkDebugUtilsMessageTypeFlagsEXT /*types*/,
                                          const VkDebugUtilsMessengerCallbackDataEXT* data,
                                          void* log) {
  auto& self = *static_cast<ValidationLog*>(log);
  if ((severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0) {
    self.messages_.fetch_add(1, std::memory_order_relaxed);
    core::logError("vulkan: {}", data->pMessage);
  } else if ((severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) != 0) {
    self.messages_.fetch_add(1, std::memory_order_relaxed);
    core::logWarning("vulkan: {}", data->pMessage);
  } else {
    core::logDebug("vulkan: {}", data->pMessage);
  }
  return VK_FALSE;
}

std::uint64_t ValidationLog::messages() const {
  return messages_.load(std::memory_order_relaxed);
}

} // namespace dwe::rhi
