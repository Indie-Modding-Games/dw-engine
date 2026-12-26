#include <RhiGpuDiagnosis.hpp>

#include <algorithm>
#include <array>
#include <string_view>

#include "diagnosis/DiagnosisText.hpp"

namespace dwe::rhi {
namespace {

using diagnosis::Amd;
using diagnosis::AmdCpu;
using diagnosis::Intel;
using diagnosis::lower;
using diagnosis::matches;
using diagnosis::Nvidia;

// From the reports of vulkan.gpuinfo.org (Android, read 2026-12-23). None of the 983 with
// Vulkan 1.3 and shaderInt64 is a Mali-G31, G51, G71, G72 or G76 on ARM's driver, nor an Adreno 6xx
// on one of Qualcomm's. The Mali-G52 and the PowerVR GE8xxx have no descriptor indexing even
// on their Vulkan 1.3 drivers. The Full families have reports with everything the renderer needs.
GpuFamilySupport phoneFamilySupport(std::string_view name) {
  // Drivers the maker did not write, which no phone comes with.
  if (matches(name, "Turnip|PurpleVK|Rutabaga|Virtio")) {
    return GpuFamilySupport::Unknown;
  }
  if (matches(name, R"(Mali-G52\b|PowerVR.*\bG[EMTX]\d)")) {
    return GpuFamilySupport::Insufficient;
  }
  if (matches(name, R"(Adreno.*\b[2-6]\d{2}L?\b|Mali-T\d|Mali-G(31|51|71|72|76)\b)")) {
    return GpuFamilySupport::NoKnownDriver;
  }
  if (matches(name, R"(Adreno.*\b(710|72[25]|73[025]|7[45]0|8\d{2})\b|Xclipse\s*\d)") ||
      matches(name, R"(Mali-G(57|68|77|78|610|615|710|715|720|925)\b|Mali-G\d-)") ||
      matches(name, R"(PowerVR.*\b[CD]XT)")) {
    return GpuFamilySupport::Full;
  }
  return GpuFamilySupport::Unknown;
}

} // namespace

GpuFamilySupport familySupport(std::uint32_t vendorId, std::string_view name, OsKind os) {
  if (os == OsKind::Android) {
    return phoneFamilySupport(name);
  }
  // From the makers' support notes (checked 2026-11-27): NVIDIA Fermi and older and AMD TeraScale
  // never had Vulkan; NVIDIA Kepler's last drivers (474.89 on Windows) stop at Vulkan 1.2; Intel
  // has no Windows Vulkan driver before the 6th generation (Skylake); on Linux Mesa's hasvk gives
  // Ivy Bridge and Haswell Vulkan 1.2 and Broadwell 1.3. AMD GCN 1 to 3 on Windows end with
  // the 22.6.1 legacy driver, whose Vulkan version is not published: unknown.
  if (vendorId == Nvidia) {
    if (matches(
            name,
            R"(GeForce\s+(8|9)\d{3}|G?T[SX]?\s*[1-3]\d{2}\b|GTX?\s*[45]\d{2}\b|Quadro\s+(FX|NVS))")) {
      return GpuFamilySupport::NoVulkan;
    }
    if (matches(name, R"(GTX\s*6\d{2}\b|GTX\s*7[6-8]0|TITAN(\s+Black|\s+Z)?\s*$)")) {
      return GpuFamilySupport::UpTo12;
    }
    return GpuFamilySupport::Full;
  }
  if (vendorId == Intel) {
    if (matches(name, R"(HD Graphics\s*(2000|3000)\b)")) {
      return GpuFamilySupport::NoVulkan;
    }
    const bool gen7 = matches(
        name,
        R"(HD Graphics\s*(2500|4000|4200|4400|4600|5000)\b|Iris(\(TM\))?\s+(Pro\s+)?Graphics\s*(5100|5200)\b)");
    const bool gen8 = matches(
        name,
        R"(HD Graphics\s*(5300|5500|5600|6000)\b|Iris(\(TM\))?\s+(Pro\s+)?Graphics\s*(6100|6200)\b)");
    const bool atom = matches(name, R"(HD Graphics\s*$)");
    if (os == OsKind::Windows && (gen7 || gen8 || atom)) {
      return GpuFamilySupport::NoVulkan;
    }
    if (gen7) {
      return GpuFamilySupport::UpTo12;
    }
    return GpuFamilySupport::Full;
  }
  if (vendorId == Amd || vendorId == AmdCpu) {
    if (matches(name, R"(Radeon\s+HD\s*[2-6]\d{3}\b)")) {
      return GpuFamilySupport::NoVulkan;
    }
    if (os == OsKind::Windows &&
        matches(name, R"(Radeon\s+HD\s*7\d{3}\b|R[79]\s*[23]\d{2}\b|R9\s+(Fury|Nano))")) {
      return GpuFamilySupport::Unknown;
    }
    return GpuFamilySupport::Full;
  }
  return GpuFamilySupport::Unknown;
}

bool knownOverlayLayer(std::string_view name) {
  // Layers that ship with overlays, recorders and injectors and are known to break a game's
  // start (checked 2026-11-27 against their manifests and engines' workarounds). Drivers' own
  // helper layers (NVIDIA Optimus, Mesa device select) are left out.
  constexpr std::array Known{"VK_LAYER_OBS_HOOK",
                             "VK_LAYER_reshade",
                             "VK_LAYER_MANGOHUD_overlay",
                             "VK_LAYER_RTSS",
                             "VK_LAYER_bandicam_helper",
                             "VK_LAYER_OW_OVERLAY",
                             "VK_LAYER_OW_OBS_HOOK",
                             "VK_LAYER_EOS_Overlay",
                             "VK_LAYER_VALVE_steam_overlay",
                             "VK_LAYER_AMD_switchable_graphics",
                             "VK_LAYER_GAMEPP",
                             "VK_LAYER_TENCENT_wegame_cross_overlay"};
  return std::ranges::any_of(
      Known, [&](std::string_view known) { return lower(name).starts_with(lower(known)); });
}

} // namespace dwe::rhi
