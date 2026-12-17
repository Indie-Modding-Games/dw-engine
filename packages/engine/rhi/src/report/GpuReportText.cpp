#include "report/GpuReportText.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <span>

namespace dwe::rhi {
namespace {

// A string the driver filled in, which may not end in a null.
template <std::size_t Size>
std::string_view reportFixedText(const char (&chars)[Size]) {
  return {chars, std::ranges::find(chars, '\0')};
}

std::string_view faultAddressText(VkDeviceFaultAddressTypeEXT type) {
  switch (type) {
  case VK_DEVICE_FAULT_ADDRESS_TYPE_READ_INVALID_EXT:
    return "invalid read";
  case VK_DEVICE_FAULT_ADDRESS_TYPE_WRITE_INVALID_EXT:
    return "invalid write";
  case VK_DEVICE_FAULT_ADDRESS_TYPE_EXECUTE_INVALID_EXT:
    return "invalid execute";
  case VK_DEVICE_FAULT_ADDRESS_TYPE_INSTRUCTION_POINTER_UNKNOWN_EXT:
    return "instruction pointer (unknown)";
  case VK_DEVICE_FAULT_ADDRESS_TYPE_INSTRUCTION_POINTER_INVALID_EXT:
    return "instruction pointer (invalid)";
  case VK_DEVICE_FAULT_ADDRESS_TYPE_INSTRUCTION_POINTER_FAULT_EXT:
    return "instruction pointer (fault)";
  default:
    return "address";
  }
}

} // namespace

std::string resultText(VkResult result) {
  switch (result) {
  case VK_SUCCESS:
    return "VK_SUCCESS";
  case VK_NOT_READY:
    return "VK_NOT_READY";
  case VK_TIMEOUT:
    return "VK_TIMEOUT";
  case VK_INCOMPLETE:
    return "VK_INCOMPLETE";
  case VK_SUBOPTIMAL_KHR:
    return "VK_SUBOPTIMAL_KHR";
  case VK_ERROR_OUT_OF_HOST_MEMORY:
    return "VK_ERROR_OUT_OF_HOST_MEMORY";
  case VK_ERROR_OUT_OF_DEVICE_MEMORY:
    return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
  case VK_ERROR_INITIALIZATION_FAILED:
    return "VK_ERROR_INITIALIZATION_FAILED";
  case VK_ERROR_DEVICE_LOST:
    return "VK_ERROR_DEVICE_LOST";
  case VK_ERROR_MEMORY_MAP_FAILED:
    return "VK_ERROR_MEMORY_MAP_FAILED";
  case VK_ERROR_LAYER_NOT_PRESENT:
    return "VK_ERROR_LAYER_NOT_PRESENT";
  case VK_ERROR_EXTENSION_NOT_PRESENT:
    return "VK_ERROR_EXTENSION_NOT_PRESENT";
  case VK_ERROR_FEATURE_NOT_PRESENT:
    return "VK_ERROR_FEATURE_NOT_PRESENT";
  case VK_ERROR_INCOMPATIBLE_DRIVER:
    return "VK_ERROR_INCOMPATIBLE_DRIVER";
  case VK_ERROR_TOO_MANY_OBJECTS:
    return "VK_ERROR_TOO_MANY_OBJECTS";
  case VK_ERROR_FORMAT_NOT_SUPPORTED:
    return "VK_ERROR_FORMAT_NOT_SUPPORTED";
  case VK_ERROR_FRAGMENTED_POOL:
    return "VK_ERROR_FRAGMENTED_POOL";
  case VK_ERROR_OUT_OF_POOL_MEMORY:
    return "VK_ERROR_OUT_OF_POOL_MEMORY";
  case VK_ERROR_SURFACE_LOST_KHR:
    return "VK_ERROR_SURFACE_LOST_KHR";
  case VK_ERROR_OUT_OF_DATE_KHR:
    return "VK_ERROR_OUT_OF_DATE_KHR";
  default:
    return std::format("VkResult {}", static_cast<int>(result));
  }
}

std::string describeDeviceFault(const VkDeviceFaultCountsEXT& counts,
                                const VkDeviceFaultInfoEXT& fault) {
  std::string text = std::format("device fault: {}\n", reportFixedText(fault.description));
  for (const VkDeviceFaultAddressInfoEXT& address :
       std::span{fault.pAddressInfos, counts.addressInfoCount}) {
    const VkDeviceSize low = address.reportedAddress & ~(address.addressPrecision - 1);
    text += std::format("  {} at {:#x}..{:#x}\n", faultAddressText(address.addressType), low,
                        low + std::max<VkDeviceSize>(address.addressPrecision, 1) - 1);
  }
  for (const VkDeviceFaultVendorInfoEXT& vendor :
       std::span{fault.pVendorInfos, counts.vendorInfoCount}) {
    text +=
        std::format("  vendor: {} (code {:#x}, data {:#x})\n", reportFixedText(vendor.description),
                    vendor.vendorFaultCode, vendor.vendorFaultData);
  }
  return text;
}

std::string
describeMarkers(std::string_view work, std::uint32_t finished, std::uint32_t recorded,
                const std::function<std::optional<std::string_view>(std::uint32_t)>& label) {
  const auto named = [&label](std::uint32_t marker) {
    return std::format("#{} {}", marker, label(marker).value_or("(too old to name)"));
  };
  if (finished > recorded) {
    return std::format("{} markers: the GPU wrote #{}, past the {} recorded\n", work, finished,
                       recorded);
  }
  return std::format("{} markers: last finished {}; first unfinished {}\n", work,
                     finished == 0 ? "none" : named(finished),
                     finished == recorded ? "none" : named(finished + 1));
}

} // namespace dwe::rhi
