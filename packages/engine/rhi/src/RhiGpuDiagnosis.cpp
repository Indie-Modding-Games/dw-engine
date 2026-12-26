#include <RhiGpuDiagnosis.hpp>

#include <vulkan/vulkan.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diagnosis/DeviceChoice.hpp"
#include "diagnosis/DiagnosisText.hpp"
#include "diagnosis/ReasonBuilder.hpp"

namespace dwe::rhi {
namespace {

using diagnosis::Amd;
using diagnosis::AmdCpu;
using diagnosis::atLeast;
using diagnosis::chooseDevice;
using diagnosis::contains;
using diagnosis::familyName;
using diagnosis::Floor;
using diagnosis::floorOf;
using diagnosis::Intel;
using diagnosis::joined;
using diagnosis::MiB;
using diagnosis::Nvidia;
using diagnosis::ReasonBuilder;
using diagnosis::resultName;
using diagnosis::unusedDedicated;
using diagnosis::vendorName;

constexpr std::uint64_t LowVram = 1024ULL * MiB;

bool basicAdapter(const AdapterFacts& adapter) {
  return contains(adapter.name, "Microsoft Basic Display") ||
         contains(adapter.name, "Microsoft Basic Render");
}

bool remoteAdapter(const AdapterFacts& adapter) {
  return contains(adapter.name, "Remote Display Adapter") ||
         contains(adapter.name, "Remote Desktop");
}

bool virtualAdapter(const AdapterFacts& adapter) {
  constexpr std::array Names{"VMware",    "VirtualBox", "Hyper-V", "QXL",   "virtio",
                             "Parallels", "Citrix",     "Bochs",   "Cirrus"};
  constexpr std::array Drivers{"vmwgfx",    "virtio_gpu", "virtio-gpu", "qxl",    "bochs",
                               "bochs-drm", "vboxvideo",  "hyperv_drm", "cirrus", "cirrus-qemu"};
  return std::ranges::any_of(Names,
                             [&](const char* name) { return contains(adapter.name, name); }) ||
         std::ranges::any_of(Drivers, [&](const char* driver) { return adapter.driver == driver; });
}

bool realVendor(std::uint32_t vendorId) {
  return vendorId == Nvidia || vendorId == Amd || vendorId == AmdCpu || vendorId == Intel;
}

int reasonRank(const Reason& reason) {
  constexpr std::array<std::string_view, 20> Order{"window-failed",
                                                   "remote-session",
                                                   "implicit-layers",
                                                   "basic-display-adapter",
                                                   "dedicated-gpu-unused",
                                                   "driver-too-old",
                                                   "no-vendor-driver",
                                                   "out-of-memory",
                                                   "device-lost",
                                                   "vulkan-too-old",
                                                   "missing-features",
                                                   "instance-failed",
                                                   "device-failed",
                                                   "virtual-machine",
                                                   "compatible-path",
                                                   "hardware-no-vulkan",
                                                   "no-gpu",
                                                   "low-vram",
                                                   "integrated-gpu",
                                                   ""};
  const auto found = std::ranges::find(Order, reason.code);
  int rank = static_cast<int>(found - Order.begin());
  if ((reason.code == "vulkan-too-old" || reason.code == "missing-features") &&
      reason.fix != Fix::Driver) {
    rank += 6;
  }
  return rank;
}

std::optional<std::string> tooOldDriver(const DeviceFacts& device, OsKind os) {
  const auto minimum = minimumDriverFor13(device.gpu.vendorId, device.driverId, os);
  if (!minimum) {
    return std::nullopt;
  }
  const std::string installed =
      decodeDriverVersion(device.gpu.vendorId, device.driverId, device.driverVersion, os);
  if (compareVersions(installed, *minimum) >= 0) {
    return std::nullopt;
  }
  return minimum;
}

// What fixes a device that misses a floor: a driver when its family reaches the floor with a newer
// one, the hardware when the family stops short.
Fix fixFor(const DeviceFacts& device, OsKind os) {
  const GpuFamilySupport family = familySupport(device.gpu.vendorId, device.gpu.name, os);
  switch (family) {
  case GpuFamilySupport::NoVulkan:
  case GpuFamilySupport::Insufficient:
    return Fix::Hardware;
  case GpuFamilySupport::NoKnownDriver:
    return Fix::NoKnownDriver;
  case GpuFamilySupport::UpTo12:
    return atLeast(device.gpu.apiVersion, 1, 2) ? Fix::Hardware : Fix::Driver;
  case GpuFamilySupport::Full:
    // A phone's driver comes with its system updates.
    if (os == OsKind::Android) {
      return Fix::Driver;
    }
    return tooOldDriver(device, os) || !atLeast(device.gpu.apiVersion, 1, 3) ? Fix::Driver
                                                                             : Fix::Unknown;
  case GpuFamilySupport::Unknown:
    return tooOldDriver(device, os) ? Fix::Driver : Fix::Unknown;
  }
  return Fix::Unknown;
}

// The 1.3 driver row applies only to a family that reaches 1.3.
std::optional<std::string> driverRow(const DeviceFacts& device, OsKind os) {
  const GpuFamilySupport family = familySupport(device.gpu.vendorId, device.gpu.name, os);
  if (family != GpuFamilySupport::Full && family != GpuFamilySupport::Unknown) {
    return std::nullopt;
  }
  return tooOldDriver(device, os);
}

void explainFailingDevice(ReasonBuilder& builder, const SystemFacts& facts, std::size_t index,
                          Severity severity) {
  const DeviceFacts& device = facts.devices[index];
  const Fix fix = fixFor(device, facts.os);
  const GpuFamilySupport family = familySupport(device.gpu.vendorId, device.gpu.name, facts.os);
  if (const auto minimum = driverRow(device, facts.os)) {
    Reason& reason = builder.about(builder.add("driver-too-old", severity, Fix::Driver), index);
    reason.params.emplace_back("minimum", *minimum);
  }
  if (!atLeast(device.gpu.apiVersion, 1, 2)) {
    Reason& reason = builder.about(builder.add("vulkan-too-old", severity, fix), index);
    reason.params.emplace_back("required", "1.2");
    reason.params.emplace_back("family", familyName(family));
    return;
  }
  const std::vector<std::string> missing = missingForCompatible12(device);
  if (!missing.empty()) {
    Reason& reason = builder.about(builder.add("missing-features", severity, fix), index);
    reason.params.emplace_back("features", joined(missing));
    reason.params.emplace_back("family", familyName(family));
  }
}

std::vector<std::string> overlayLayers(const SystemFacts& facts) {
  std::vector<std::string> names;
  for (const LayerFacts& layer : facts.implicitLayers) {
    if (knownOverlayLayer(layer.name) && std::ranges::find(names, layer.name) == names.end()) {
      names.push_back(layer.name);
    }
  }
  return names;
}

void explainNoVulkanGpu(ReasonBuilder& builder, const SystemFacts& facts) {
  if (facts.driversNarrowed) {
    return;
  }
  if (const auto basic = std::ranges::find_if(facts.adapters, basicAdapter);
      basic != facts.adapters.end()) {
    Reason& reason = builder.add("basic-display-adapter", Severity::Blocker, Fix::Driver);
    reason.params.emplace_back("adapter", basic->name);
    reason.params.emplace_back("vendor", vendorName(basic->vendorId));
    return;
  }
  if (facts.virtualMachine || std::ranges::any_of(facts.adapters, virtualAdapter)) {
    builder.add("virtual-machine", Severity::Blocker, Fix::Settings);
    return;
  }
  bool named = false;
  for (const AdapterFacts& adapter : facts.adapters) {
    if (!realVendor(adapter.vendorId) || remoteAdapter(adapter)) {
      continue;
    }
    named = true;
    const GpuFamilySupport family = familySupport(adapter.vendorId, adapter.name, facts.os);
    const bool hardware = family == GpuFamilySupport::NoVulkan;
    Reason& reason = builder.add(hardware ? "hardware-no-vulkan" : "no-vendor-driver",
                                 Severity::Blocker, hardware ? Fix::Hardware : Fix::Driver);
    reason.params.emplace_back(
        "adapter", adapter.name.empty()
                       ? std::format("{:#06x}:{:#06x}", adapter.vendorId, adapter.deviceId)
                       : adapter.name);
    reason.params.emplace_back("vendor", vendorName(adapter.vendorId));
    if (!adapter.driver.empty()) {
      reason.params.emplace_back("kernel", adapter.driver);
    }
  }
  if (!named && !facts.remoteSession) {
    builder.add("no-gpu", Severity::Blocker, Fix::Unknown);
  }
}

void explainStart(ReasonBuilder& builder, const SystemFacts& facts,
                  std::optional<std::size_t> chosen) {
  if (!facts.start || facts.start->stage == StartStage::Window) {
    return;
  }
  const StartFailure& start = *facts.start;
  const auto withDevice = [&](Reason& reason) -> Reason& {
    if (chosen) {
      builder.about(reason, *chosen);
    }
    reason.params.emplace_back("result", resultName(start.result));
    reason.detail = start.message;
    return reason;
  };
  if (start.result == VK_ERROR_OUT_OF_DEVICE_MEMORY ||
      start.result == VK_ERROR_OUT_OF_HOST_MEMORY) {
    Reason& reason = withDevice(builder.add("out-of-memory", Severity::Blocker, Fix::Settings));
    if (chosen) {
      reason.params.emplace_back("vram", std::to_string(facts.devices[*chosen].vramBytes / MiB));
    }
  } else if (start.result == VK_ERROR_DEVICE_LOST || start.stage == StartStage::Running) {
    withDevice(builder.add("device-lost", Severity::Blocker, Fix::Driver));
  } else if (start.stage == StartStage::Surface) {
    withDevice(builder.add("window-failed", Severity::Blocker, Fix::Settings));
  } else if (start.stage == StartStage::Instance && !builder.has("instance-failed")) {
    withDevice(builder.add("instance-failed", Severity::Blocker, Fix::Driver));
  } else if (start.stage == StartStage::Device) {
    withDevice(builder.add("device-failed", Severity::Blocker, Fix::Driver));
  }
}

void addDedicated(Reason& reason, const AdapterFacts& dedicated) {
  reason.params.emplace_back("dedicated", dedicated.name);
  reason.params.emplace_back("dedicatedVendor", vendorName(dedicated.vendorId));
}

void explainSession(ReasonBuilder& builder, const SystemFacts& facts, bool noDriverAtAll) {
  if (facts.start && facts.start->stage == StartStage::Window) {
    Reason& reason = builder.add("window-failed", Severity::Blocker, Fix::Settings);
    reason.detail = facts.start->message;
    if (facts.os == OsKind::Linux && !facts.displayAvailable) {
      reason.params.emplace_back("display", "none");
    }
  }
  if (facts.remoteSession || std::ranges::any_of(facts.adapters, remoteAdapter)) {
    builder.add("remote-session", Severity::Blocker, Fix::Settings);
  }
  const bool startFailed = facts.start && facts.start->stage != StartStage::Window;
  if (const std::vector<std::string> overlays = overlayLayers(facts);
      !overlays.empty() && (!facts.instanceCreated || startFailed)) {
    builder.add("implicit-layers", Severity::Blocker, Fix::Settings)
        .params.emplace_back("layers", joined(overlays));
  }
  if (!facts.instanceCreated && !noDriverAtAll) {
    builder.add("instance-failed", Severity::Blocker, Fix::Driver)
        .params.emplace_back("result", resultName(facts.instanceResult));
  }
}

// No device reaches a floor, or only a software one does.
void explainNoUsableGpu(ReasonBuilder& builder, const SystemFacts& facts,
                        std::optional<std::size_t>& chosen, bool noDriverAtAll) {
  const bool anyReal = std::ranges::any_of(
      facts.devices, [](const DeviceFacts& d) { return d.gpu.kind != GpuKind::Software; });
  const bool softwareOnly = chosen.has_value();
  if (!anyReal && (facts.instanceCreated || noDriverAtAll)) {
    explainNoVulkanGpu(builder, facts);
  }
  for (std::size_t i = 0; i < facts.devices.size(); ++i) {
    if (facts.devices[i].gpu.kind != GpuKind::Software) {
      explainFailingDevice(builder, facts, i, Severity::Blocker);
    }
  }
  if (const AdapterFacts* dedicated = unusedDedicated(facts, 0); dedicated && anyReal) {
    addDedicated(builder.add("dedicated-gpu-unused", Severity::Blocker, Fix::Driver), *dedicated);
  }
  if (softwareOnly && facts.driversNarrowed) {
    chosen.reset();
  }
}

void explainIntegrated(ReasonBuilder& builder, const SystemFacts& facts, std::size_t chosen) {
  const DeviceFacts& device = facts.devices[chosen];
  if (const AdapterFacts* dedicated = unusedDedicated(facts, device.gpu.vendorId)) {
    addDedicated(
        builder.about(builder.add("dedicated-gpu-unused", Severity::Warning, Fix::Driver), chosen),
        *dedicated);
  }
  for (std::size_t i = 0; i < facts.devices.size(); ++i) {
    if (facts.devices[i].gpu.kind == GpuKind::Discrete &&
        floorOf(facts.devices[i]) == Floor::None) {
      explainFailingDevice(builder, facts, i, Severity::Warning);
    }
  }
  builder.about(builder.add("integrated-gpu", Severity::Info, Fix::Hardware), chosen);
}

void explainChosenGpu(ReasonBuilder& builder, const SystemFacts& facts, std::size_t chosen) {
  const DeviceFacts& device = facts.devices[chosen];
  if (floorOf(device) == Floor::Compatible12) {
    const Fix fix = fixFor(device, facts.os);
    Reason& reason = builder.about(builder.add("compatible-path", Severity::Warning, fix), chosen);
    reason.params.emplace_back("features", joined(missingForCore13(device)));
    if (const auto minimum = driverRow(device, facts.os)) {
      builder.about(builder.add("driver-too-old", Severity::Warning, Fix::Driver), chosen)
          .params.emplace_back("minimum", *minimum);
    }
  }
  // Every phone GPU is integrated: there is no better one to point at.
  if (device.gpu.kind == GpuKind::Integrated && facts.os != OsKind::Android) {
    explainIntegrated(builder, facts, chosen);
  }
  if (device.gpu.kind == GpuKind::Virtual) {
    builder.about(builder.add("virtual-machine", Severity::Warning, Fix::Settings), chosen);
  }
  if (device.gpu.kind == GpuKind::Discrete && device.vramBytes > 0 && device.vramBytes < LowVram) {
    builder.about(builder.add("low-vram", Severity::Warning, Fix::Hardware), chosen)
        .params.emplace_back("vram", std::to_string(device.vramBytes / MiB));
  }
}

} // namespace

std::string_view Reason::param(std::string_view key) const {
  for (const auto& [name, value] : params) {
    if (name == key) {
      return value;
    }
  }
  return {};
}

Diagnosis diagnose(const SystemFacts& facts) {
  ReasonBuilder builder{facts};
  Diagnosis diagnosis;
  const bool noDriverAtAll =
      !facts.instanceCreated && facts.instanceResult == VK_ERROR_INCOMPATIBLE_DRIVER;
  explainSession(builder, facts, noDriverAtAll);
  diagnosis.chosen = chooseDevice(facts);
  if (!diagnosis.chosen || facts.devices[*diagnosis.chosen].gpu.kind == GpuKind::Software) {
    explainNoUsableGpu(builder, facts, diagnosis.chosen, noDriverAtAll);
  } else {
    explainChosenGpu(builder, facts, *diagnosis.chosen);
  }
  explainStart(builder, facts, diagnosis.chosen);
  diagnosis.reasons = builder.take();
  std::ranges::stable_sort(diagnosis.reasons, [](const Reason& a, const Reason& b) {
    return std::pair{a.severity, reasonRank(a)} < std::pair{b.severity, reasonRank(b)};
  });
  return diagnosis;
}

} // namespace dwe::rhi
