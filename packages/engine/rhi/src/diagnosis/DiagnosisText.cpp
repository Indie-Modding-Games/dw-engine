#include "diagnosis/DiagnosisText.hpp"

#include <vulkan/vulkan.h>

#include <algorithm>
#include <format>
#include <regex>

namespace dwe::rhi::diagnosis {

std::string apiText(std::uint32_t version) {
  return std::format("{}.{}", VK_API_VERSION_MAJOR(version), VK_API_VERSION_MINOR(version));
}

bool atLeast(std::uint32_t version, std::uint32_t major, std::uint32_t minor) {
  const std::uint32_t got = VK_API_VERSION_MAJOR(version);
  return got > major || (got == major && VK_API_VERSION_MINOR(version) >= minor);
}

std::string joined(const std::vector<std::string>& items) {
  std::string text;
  for (const std::string& item : items) {
    text += text.empty() ? item : ", " + item;
  }
  return text;
}

std::string lower(std::string_view text) {
  std::string out{text};
  std::ranges::transform(out, out.begin(), [](char c) {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
  });
  return out;
}

bool contains(std::string_view text, std::string_view part) {
  return lower(text).find(lower(part)) != std::string::npos;
}

bool matches(std::string_view text, const char* pattern) {
  const std::regex expression{pattern, std::regex::icase | std::regex::ECMAScript};
  return std::regex_search(text.begin(), text.end(), expression);
}

std::string_view vendorName(std::uint32_t vendorId) {
  switch (vendorId) {
  case Nvidia:
    return "nvidia";
  case Amd:
  case AmdCpu:
    return "amd";
  case Intel:
    return "intel";
  default:
    return "other";
  }
}

std::string_view familyName(GpuFamilySupport support) {
  switch (support) {
  case GpuFamilySupport::NoVulkan:
    return "no-vulkan";
  case GpuFamilySupport::UpTo12:
    return "up-to-1.2";
  case GpuFamilySupport::Insufficient:
    return "insufficient";
  case GpuFamilySupport::NoKnownDriver:
    return "no-known-driver";
  case GpuFamilySupport::Full:
    return "full";
  case GpuFamilySupport::Unknown:
    return "unknown";
  }
  return "unknown";
}

std::string resultName(std::int32_t result) {
  switch (result) {
  case VK_SUCCESS:
    return "VK_SUCCESS";
  case VK_ERROR_OUT_OF_HOST_MEMORY:
    return "VK_ERROR_OUT_OF_HOST_MEMORY";
  case VK_ERROR_OUT_OF_DEVICE_MEMORY:
    return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
  case VK_ERROR_INITIALIZATION_FAILED:
    return "VK_ERROR_INITIALIZATION_FAILED";
  case VK_ERROR_DEVICE_LOST:
    return "VK_ERROR_DEVICE_LOST";
  case VK_ERROR_LAYER_NOT_PRESENT:
    return "VK_ERROR_LAYER_NOT_PRESENT";
  case VK_ERROR_EXTENSION_NOT_PRESENT:
    return "VK_ERROR_EXTENSION_NOT_PRESENT";
  case VK_ERROR_FEATURE_NOT_PRESENT:
    return "VK_ERROR_FEATURE_NOT_PRESENT";
  case VK_ERROR_INCOMPATIBLE_DRIVER:
    return "VK_ERROR_INCOMPATIBLE_DRIVER";
  case VK_ERROR_SURFACE_LOST_KHR:
    return "VK_ERROR_SURFACE_LOST_KHR";
  case VK_ERROR_NATIVE_WINDOW_IN_USE_KHR:
    return "VK_ERROR_NATIVE_WINDOW_IN_USE_KHR";
  default:
    return std::format("VkResult {}", result);
  }
}

} // namespace dwe::rhi::diagnosis
