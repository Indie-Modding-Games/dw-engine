#include <RhiGpuDiagnosis.hpp>

#include <nlohmann/json.hpp>
#include <vulkan/vulkan.h>

#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "VulkanCalls.hpp"
#include "diagnosis/DiagnosisText.hpp"

namespace dwe::rhi {

using diagnosis::apiText;
using diagnosis::MiB;
using diagnosis::resultName;

std::string_view severityName(Severity severity) {
  switch (severity) {
  case Severity::Blocker:
    return "blocker";
  case Severity::Warning:
    return "warning";
  case Severity::Info:
    return "info";
  }
  return "info";
}

std::string_view fixName(Fix fix) {
  switch (fix) {
  case Fix::Driver:
    return "driver";
  case Fix::Hardware:
    return "hardware";
  case Fix::NoKnownDriver:
    return "no-known-driver";
  case Fix::Settings:
    return "settings";
  case Fix::Unknown:
    return "unknown";
  }
  return "unknown";
}

std::string_view osName(OsKind os) {
  switch (os) {
  case OsKind::Windows:
    return "windows";
  case OsKind::Linux:
    return "linux";
  case OsKind::MacOs:
    return "macos";
  case OsKind::Android:
    return "android";
  }
  return "linux";
}

std::string diagnosisJson(const SystemFacts& facts, const Diagnosis& diagnosis) {
  using nlohmann::json;
  json gpus = json::array();
  for (const DeviceFacts& device : facts.devices) {
    const std::vector<std::string> missing13 = missingForCore13(device);
    const std::vector<std::string> missing12 = missingForCompatible12(device);
    gpus.push_back({
        {"name", device.gpu.name},
        {"vendor", std::format("{:#06x}", device.gpu.vendorId)},
        {"device", std::format("{:#06x}", device.deviceId)},
        {"kind", gpuKindName(device.gpu.kind)},
        {"api", std::format("{}.{}.{}", VK_API_VERSION_MAJOR(device.gpu.apiVersion),
                            VK_API_VERSION_MINOR(device.gpu.apiVersion),
                            VK_API_VERSION_PATCH(device.gpu.apiVersion))},
        {"driver", device.gpu.driver},
        {"driverVersion",
         decodeDriverVersion(device.gpu.vendorId, device.driverId, device.driverVersion, facts.os)},
        {"vramMiB", device.vramBytes / MiB},
        {"floor", missing13.empty() ? "1.3" : (missing12.empty() ? "1.2" : "none")},
        {"missing", missing12.empty() ? missing13 : missing12},
    });
  }
  json adapters = json::array();
  for (const AdapterFacts& adapter : facts.adapters) {
    adapters.push_back({{"name", adapter.name},
                        {"vendor", std::format("{:#06x}", adapter.vendorId)},
                        {"device", std::format("{:#06x}", adapter.deviceId)},
                        {"driver", adapter.driver}});
  }
  json layers = json::array();
  for (const LayerFacts& layer : facts.implicitLayers) {
    layers.push_back({{"name", layer.name}, {"manifest", layer.manifest}});
  }
  json reasons = json::array();
  for (const Reason& reason : diagnosis.reasons) {
    json params = json::object();
    for (const auto& [key, value] : reason.params) {
      params[key] = value;
    }
    json item = {{"code", reason.code},
                 {"severity", severityName(reason.severity)},
                 {"fix", fixName(reason.fix)},
                 {"params", params},
                 {"detail", reason.detail}};
    if (reason.device) {
      item["gpu"] = *reason.device;
    }
    reasons.push_back(std::move(item));
  }
  json root = {
      {"version", 1},
      {"os", osName(facts.os)},
      {"loader",
       {{"version", apiText(facts.loaderVersion)},
        {"instance", facts.instanceCreated ? "VK_SUCCESS" : resultName(facts.instanceResult)}}},
      {"remote", facts.remoteSession},
      {"virtual", facts.virtualMachine},
      {"laptop", facts.laptop},
      {"narrowed", facts.driversNarrowed},
      {"gpus", gpus},
      {"adapters", adapters},
      {"layers", layers},
      {"reasons", reasons},
  };
  root["chosen"] = diagnosis.chosen ? json(*diagnosis.chosen) : json(nullptr);
  if (facts.start) {
    root["start"] = {{"result", resultName(facts.start->result)},
                     {"message", facts.start->message}};
  }
  return root.dump(-1, ' ', false, json::error_handler_t::replace);
}

} // namespace dwe::rhi
