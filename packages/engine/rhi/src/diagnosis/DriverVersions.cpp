#include <RhiGpuDiagnosis.hpp>

#include <vulkan/vulkan.h>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "diagnosis/DiagnosisText.hpp"

namespace dwe::rhi {
namespace {

using diagnosis::Intel;
using diagnosis::Nvidia;

bool mesaDriver(std::uint32_t driverId) {
  switch (driverId) {
  case VK_DRIVER_ID_MESA_RADV:
  case VK_DRIVER_ID_INTEL_OPEN_SOURCE_MESA:
  case VK_DRIVER_ID_MESA_LLVMPIPE:
  case VK_DRIVER_ID_MESA_TURNIP:
  case VK_DRIVER_ID_MESA_V3DV:
  case VK_DRIVER_ID_MESA_PANVK:
  case VK_DRIVER_ID_MESA_VENUS:
  case VK_DRIVER_ID_MESA_DOZEN:
  case VK_DRIVER_ID_MESA_NVK:
  case VK_DRIVER_ID_IMAGINATION_OPEN_SOURCE_MESA:
  case VK_DRIVER_ID_MESA_HONEYKRISP:
    return true;
  default:
    return false;
  }
}

} // namespace

std::string decodeDriverVersion(std::uint32_t vendorId, std::uint32_t driverId, std::uint32_t raw,
                                OsKind os) {
  const bool nvidia =
      driverId == VK_DRIVER_ID_NVIDIA_PROPRIETARY || (driverId == 0 && vendorId == Nvidia);
  if (nvidia) {
    const std::uint32_t major = (raw >> 22U) & 0x3ffU;
    const std::uint32_t minor = (raw >> 14U) & 0xffU;
    const std::uint32_t patch = (raw >> 6U) & 0xffU;
    return patch == 0 ? std::format("{}.{:02}", major, minor)
                      : std::format("{}.{:02}.{:02}", major, minor, patch);
  }
  const bool intelWindows = driverId == VK_DRIVER_ID_INTEL_PROPRIETARY_WINDOWS ||
                            (driverId == 0 && vendorId == Intel && os == OsKind::Windows);
  if (intelWindows) {
    return std::format("{}.{}", raw >> 14U, raw & 0x3fffU);
  }
  return std::format("{}.{}.{}", VK_API_VERSION_MAJOR(raw) | (VK_API_VERSION_VARIANT(raw) << 7U),
                     VK_API_VERSION_MINOR(raw), VK_API_VERSION_PATCH(raw));
}

std::optional<std::string> minimumDriverFor13(std::uint32_t vendorId, std::uint32_t driverId,
                                              OsKind os) {
  // First drivers with Vulkan 1.3, from the makers' notes (checked 2026-11-27):
  //  - NVIDIA: 511.65 on Windows, 510.47.03 on Linux (release notes, production branch,
  //    2022-02-01); developer.nvidia.com/vulkan-driver had 473.11 and 470.62.22 betas before.
  //  - Intel on Windows: 30.0.101.1660 (geeks3d, 2022-04-01; Intel's own notes were not reachable).
  //  - Mesa (RADV, ANV): 22.0.0 (docs.mesa3d.org/relnotes/22.0.0.html, 2022-03-09).
  //  - AMD's own driver reports its Vulkan driver version (2.0.x), not the Adrenalin one, so it has
  //    no row: its devices are judged by the Vulkan version they report.
  if (driverId == VK_DRIVER_ID_MESA_RADV || driverId == VK_DRIVER_ID_INTEL_OPEN_SOURCE_MESA) {
    return "22.0.0";
  }
  if (mesaDriver(driverId)) {
    return std::nullopt;
  }
  if (driverId == VK_DRIVER_ID_NVIDIA_PROPRIETARY || (driverId == 0 && vendorId == Nvidia)) {
    if (os == OsKind::Windows) {
      return "511.65";
    }
    if (os == OsKind::Linux) {
      return "510.47.03";
    }
    return std::nullopt;
  }
  if (driverId == VK_DRIVER_ID_INTEL_PROPRIETARY_WINDOWS ||
      (driverId == 0 && vendorId == Intel && os == OsKind::Windows)) {
    return "101.1660";
  }
  return std::nullopt;
}

int compareVersions(std::string_view left, std::string_view right) {
  const auto parts = [](std::string_view text) {
    std::vector<unsigned> numbers;
    const char* at = text.data();
    const char* end = text.data() + text.size();
    while (at < end) {
      unsigned value = 0;
      const auto [next, error] = std::from_chars(at, end, value);
      numbers.push_back(error == std::errc{} ? value : 0U);
      at = std::find(next, end, '.');
      if (at != end) {
        ++at;
      }
    }
    return numbers;
  };
  std::vector<unsigned> a = parts(left);
  std::vector<unsigned> b = parts(right);
  const std::size_t size = std::max(a.size(), b.size());
  a.resize(size, 0);
  b.resize(size, 0);
  const auto order = a <=> b;
  return order < 0 ? -1 : (order > 0 ? 1 : 0);
}

} // namespace dwe::rhi
