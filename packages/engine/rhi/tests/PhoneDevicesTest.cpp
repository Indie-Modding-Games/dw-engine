#include <RhiGpuDiagnosis.hpp>
#include <VulkanPath.hpp>

#include <doctest/doctest.h>
#include <vulkan/vulkan.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace dwe::rhi;

namespace {

// What a phone's driver has of what separates one phone from another. Every other feature the
// renderer needs is there in all the reports below.
enum Has : std::uint8_t {
  Nothing = 0,
  Int64 = 1U << 0U,
  Indexing = 1U << 1U,
  DynamicRendering = 1U << 2U,
  Synchronization2 = 1U << 3U,
  Anisotropy = 1U << 4U,
  Addresses = 1U << 5U,
};

constexpr std::uint8_t Common = Anisotropy | Addresses;
constexpr std::uint8_t All = Common | Int64 | Indexing | DynamicRendering | Synchronization2;
constexpr std::uint8_t NoInt64 = All & ~Int64;

// One report of vulkan.gpuinfo.org (displayreport.php?id=<report>), read 2026-12-23, and what the
// game does on that phone today. `path` is none when it cannot run.
struct Phone {
  int report;
  std::string_view model;
  std::string_view gpu;
  std::uint32_t api;
  std::uint8_t has;
  std::optional<VulkanPath> path;
  Fix fix = Fix::Unknown;
};

constexpr std::uint32_t api(std::uint32_t minor, std::uint32_t patch) {
  return VK_MAKE_API_VERSION(0, 1, minor, patch);
}

constexpr auto Old = std::optional<VulkanPath>{};
constexpr auto Core13 = std::optional{VulkanPath::Core13};
constexpr auto Core14 = std::optional{VulkanPath::Core14};

constexpr std::array Phones{
    Phone{54427, "OPPO CPH2565", "Adreno (TM) 610", api(1, 128),
          Common | Indexing | Synchronization2, Old, Fix::NoKnownDriver},
    Phone{54229, "HONOR RBN-NX3", "Adreno (TM) 619", api(1, 128), Common, Old, Fix::NoKnownDriver},
    Phone{49390, "motorola moto g85 5G", "Adreno (TM) 619", api(3, 128), NoInt64, Old,
          Fix::NoKnownDriver},
    Phone{53290, "samsung SM-A528B", "Adreno (TM) 642L", api(1, 128), Common | Indexing, Old,
          Fix::NoKnownDriver},
    Phone{54269, "OnePlus IN2021", "Adreno (TM) 650", api(1, 128), Common, Old, Fix::NoKnownDriver},
    Phone{54496, "samsung SM-G998W", "Adreno (TM) 660", api(1, 128), Common | Indexing, Old,
          Fix::NoKnownDriver},
    Phone{49420, "Xiaomi 23049PCD8G", "Adreno (TM) 725", api(1, 128),
          Common | Indexing | Synchronization2, Old, Fix::Driver},
    Phone{43617, "Xiaomi 23049PCD8G", "Adreno (TM) 725", api(3, 128), All, Core13},
    Phone{54185, "samsung SM-S711W", "Adreno (TM) 730", api(1, 128),
          Common | Indexing | Synchronization2, Old, Fix::Driver},
    Phone{54222, "Xiaomi 22081212C", "Adreno (TM) 730", api(3, 128), All, Core13},
    Phone{54475, "OnePlus CPH2585", "Adreno (TM) 740", api(3, 128), NoInt64, Old, Fix::Driver},
    Phone{53683, "samsung SM-S928B", "Adreno (TM) 750", api(3, 128), All, Core13},
    Phone{53741, "vivo V2333", "Mali-G52 MC2", api(1, 177), Common, Old, Fix::Hardware},
    Phone{54243, "Xiaomi 25078PC3EE", "Mali-G52 MC2", api(3, 278), All & ~Indexing, Old,
          Fix::Hardware},
    Phone{54319, "motorola moto g77", "Mali-G57 MC2", api(3, 219), NoInt64, Old, Fix::Driver},
    Phone{54215, "Xiaomi 25040RP0AC", "Mali-G57 MC2", api(3, 303), All, Core13},
    Phone{54439, "samsung SM-M176B", "Mali-G68", api(3, 219), NoInt64, Old, Fix::Driver},
    Phone{54109, "samsung SM-A346M", "Mali-G68 MC4", api(3, 278), All, Core13},
    Phone{47240, "samsung SM-G973F", "Mali-G76", api(1, 213), Common | Synchronization2, Old,
          Fix::NoKnownDriver},
    Phone{53966, "Google Pixel Fold", "Mali-G710", api(4, 343), All, Core14},
    Phone{52734, "OnePlus OPD2203", "Mali-G710 MC10", api(1, 177), Common | Indexing, Old,
          Fix::Driver},
    Phone{51862, "Xiaomi 23078PND5G", "Mali-G715-Immortalis MC11", api(3, 219), NoInt64, Old,
          Fix::Driver},
    Phone{51222, "Google Pixel 9", "Mali-G715", api(4, 343), All, Core14},
    Phone{53986, "samsung SM-S921B", "Samsung Xclipse 940", api(3, 304), All, Core13},
    Phone{50343, "samsung SM-A376U1", "Samsung Xclipse 530", api(3, 279), All, Core13},
    Phone{54463, "LUNA T10", "PowerVR Rogue GE8320", api(1, 131), Int64, Old, Fix::Hardware},
    Phone{54332, "Mobicel Spectra_J2", "PowerVR Rogue GE8322", api(3, 277), All & ~Indexing, Old,
          Fix::Hardware},
    Phone{54280, "motorola moto g73 5G", "PowerVR B-Series BXM-8-256", api(1, 170),
          Addresses | Int64 | Indexing | Synchronization2, Old, Fix::Unknown},
    Phone{54199, "Google Pixel 11 Pro", "PowerVR C-Series CXTP-48-1536", api(4, 344), All, Core14},
};

DeviceFacts deviceOf(const Phone& phone) {
  const auto has = [&phone](Has feature) { return (phone.has & feature) != 0; };
  const bool core13 = versionAtLeast(phone.api, 1, 3);
  DeviceCaps caps;
  caps.shaderInt64 = has(Int64);
  caps.samplerAnisotropy = has(Anisotropy);
  caps.bufferDeviceAddress = has(Addresses);
  caps.descriptorIndexing = has(Indexing);
  caps.runtimeDescriptorArray = has(Indexing);
  caps.descriptorBindingPartiallyBound = has(Indexing);
  caps.descriptorBindingSampledImageUpdateAfterBind = has(Indexing);
  caps.descriptorBindingUpdateUnusedWhilePending = has(Indexing);
  caps.shaderSampledImageArrayNonUniformIndexing = has(Indexing);
  caps.dynamicRendering = core13 && has(DynamicRendering);
  caps.synchronization2 = core13 && has(Synchronization2);
  caps.dynamicRenderingExtension = has(DynamicRendering);
  caps.synchronization2Extension = has(Synchronization2);
  return {.gpu = GpuInfo{.name = std::string{phone.gpu},
                         .vendorId = 0x5143,
                         .kind = GpuKind::Integrated,
                         .apiVersion = phone.api,
                         .driver = "phone"},
          .deviceId = 1,
          .driverVersion = 1,
          .driverId = 0,
          .vramBytes = 0,
          .caps = caps};
}

SystemFacts phoneWith(DeviceFacts device) {
  SystemFacts facts;
  facts.os = OsKind::Android;
  facts.devices = {std::move(device)};
  return facts;
}

// The path Device::create ends on: the 1.2 mode only when the device misses the 1.3 floor.
std::optional<VulkanPath> pathOf(const DeviceFacts& device) {
  const VulkanSupport support{.instanceVersion = VK_API_VERSION_1_4,
                              .deviceVersion = device.gpu.apiVersion,
                              .hostImageCopy = false,
                              .hostCopyToShaderRead = false};
  if (missingForCore13(device).empty()) {
    return chooseVulkanPath(support, false, false).path;
  }
  if (missingForCompatible12(device).empty()) {
    return chooseVulkanPath(support, true, false).path;
  }
  return std::nullopt;
}

const Phone& phoneOf(int report) {
  return *std::ranges::find(Phones, report, &Phone::report);
}

} // namespace

TEST_CASE("each phone takes the path its driver allows, or says what fixes it") {
  for (const Phone& phone : Phones) {
    CAPTURE(phone.report);
    CAPTURE(phone.model);
    CAPTURE(phone.gpu);
    const DeviceFacts device = deviceOf(phone);
    const Diagnosis diagnosis = diagnose(phoneWith(device));
    CHECK(pathOf(device) == phone.path);
    CHECK(diagnosis.chosen.has_value() == phone.path.has_value());
    if (phone.path) {
      CHECK(diagnosis.reasons.empty());
      continue;
    }
    REQUIRE(diagnosis.reasons.size() == 1);
    CHECK(diagnosis.reasons[0].severity == Severity::Blocker);
    CHECK(diagnosis.reasons[0].fix == phone.fix);
    CHECK(diagnosis.reasons[0].code ==
          (versionAtLeast(phone.api, 1, 2) ? "missing-features" : "vulkan-too-old"));
  }
}

TEST_CASE("a phone that only misses shaderInt64 is told so, never that it is fine") {
  const Diagnosis diagnosis = diagnose(phoneWith(deviceOf(phoneOf(54475))));
  CHECK_FALSE(diagnosis.chosen);
  REQUIRE(diagnosis.reasons.size() == 1);
  CHECK(diagnosis.reasons[0].param("features") == "shaderInt64");
}

TEST_CASE("a phone without a known driver is not told that none will ever do") {
  const SystemFacts facts = phoneWith(deviceOf(phoneOf(54269)));
  CHECK(diagnosisJson(facts, diagnose(facts)).contains(R"("fix":"no-known-driver")"));
}

TEST_CASE("a Vulkan 1.2 phone with both extensions plays in the compatible mode") {
  DeviceFacts device = deviceOf(phoneOf(43617));
  device.gpu.apiVersion = api(2, 200);
  device.caps.dynamicRendering = false;
  device.caps.synchronization2 = false;
  CHECK(pathOf(device) == VulkanPath::Compatible12);
  const Diagnosis diagnosis = diagnose(phoneWith(device));
  CHECK(diagnosis.chosen == 0);
  REQUIRE(diagnosis.reasons.size() == 1);
  CHECK(diagnosis.reasons[0].code == "compatible-path");
  CHECK(diagnosis.reasons[0].severity == Severity::Warning);
}

TEST_CASE("a driver from outside the phone's maker says nothing about its family") {
  CHECK(familySupport(0x5143, "Turnip Adreno (TM) 650", OsKind::Android) ==
        GpuFamilySupport::Unknown);
  CHECK(familySupport(0x5143, "Adreno (TM) 650", OsKind::Android) ==
        GpuFamilySupport::NoKnownDriver);
  CHECK(familySupport(0x13b5, "Mali-G52 MC2", OsKind::Android) == GpuFamilySupport::Insufficient);
  CHECK(familySupport(0x5143, "Adreno (TM) 830", OsKind::Android) == GpuFamilySupport::Full);
  CHECK(familySupport(0x13b5, "Mali-G1-Ultra MC12", OsKind::Android) == GpuFamilySupport::Full);
}

TEST_CASE("the JSON names the phone's system") {
  const SystemFacts facts = phoneWith(deviceOf(phoneOf(49420)));
  CHECK(diagnosisJson(facts, diagnose(facts)).contains(R"("os":"android")"));
}
