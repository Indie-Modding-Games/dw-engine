#include "diagnosis/DeviceChoice.hpp"

#include <algorithm>
#include <utility>

#include "diagnosis/DiagnosisText.hpp"

namespace dwe::rhi::diagnosis {
namespace {

int kindRank(GpuKind kind) {
  switch (kind) {
  case GpuKind::Discrete:
    return 0;
  case GpuKind::Integrated:
    return 1;
  case GpuKind::Virtual:
    return 2;
  case GpuKind::Other:
    return 3;
  case GpuKind::Software:
    return 4;
  }
  return 4;
}

} // namespace

Floor floorOf(const DeviceFacts& device) {
  if (missingForCore13(device).empty()) {
    return Floor::Core13;
  }
  if (missingForCompatible12(device).empty()) {
    return Floor::Compatible12;
  }
  return Floor::None;
}

std::optional<std::size_t> chooseDevice(const SystemFacts& facts) {
  std::optional<std::size_t> chosen;
  for (std::size_t i = 0; i < facts.devices.size(); ++i) {
    const DeviceFacts& device = facts.devices[i];
    if (floorOf(device) == Floor::None) {
      continue;
    }
    if (!chosen) {
      chosen = i;
      continue;
    }
    const DeviceFacts& best = facts.devices[*chosen];
    const auto key = [](const DeviceFacts& d) {
      return std::pair{kindRank(d.gpu.kind), floorOf(d) == Floor::Core13 ? 0 : 1};
    };
    if (key(device) < key(best)) {
      chosen = i;
    }
  }
  return chosen;
}

const AdapterFacts* unusedDedicated(const SystemFacts& facts, std::uint32_t chosenVendor) {
  for (const AdapterFacts& adapter : facts.adapters) {
    const bool dedicatedVendor =
        adapter.vendorId == Nvidia || (adapter.vendorId == Amd && chosenVendor != Amd);
    if (!dedicatedVendor || adapter.vendorId == chosenVendor) {
      continue;
    }
    const bool inVulkan = std::ranges::any_of(facts.devices, [&](const DeviceFacts& d) {
      return d.gpu.vendorId == adapter.vendorId &&
             (adapter.deviceId == 0 || d.deviceId == adapter.deviceId);
    });
    if (!inVulkan) {
      return &adapter;
    }
  }
  return nullptr;
}

} // namespace dwe::rhi::diagnosis
