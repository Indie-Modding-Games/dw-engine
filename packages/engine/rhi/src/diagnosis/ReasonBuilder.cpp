#include "diagnosis/ReasonBuilder.hpp"

#include <algorithm>
#include <optional>
#include <string>

#include "diagnosis/DiagnosisText.hpp"

namespace dwe::rhi::diagnosis {

Reason& ReasonBuilder::add(std::string_view code, Severity severity, Fix fix) {
  reasons_.push_back({.code = std::string{code},
                      .severity = severity,
                      .fix = fix,
                      .device = std::nullopt,
                      .params = {},
                      .detail = {}});
  return reasons_.back();
}

Reason& ReasonBuilder::about(Reason& reason, std::size_t index) const {
  const DeviceFacts& device = facts_->devices[index];
  reason.device = index;
  reason.params.emplace_back("gpu", device.gpu.name);
  reason.params.emplace_back("vendor", vendorName(device.gpu.vendorId));
  reason.params.emplace_back("driver", decodeDriverVersion(device.gpu.vendorId, device.driverId,
                                                           device.driverVersion, facts_->os));
  reason.params.emplace_back("api", apiText(device.gpu.apiVersion));
  return reason;
}

bool ReasonBuilder::has(std::string_view code) const {
  return std::ranges::any_of(reasons_, [&](const Reason& r) { return r.code == code; });
}

} // namespace dwe::rhi::diagnosis
