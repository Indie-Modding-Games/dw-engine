#pragma once

#include <RhiGpuDiagnosis.hpp>

#include <cstddef>
#include <string_view>
#include <vector>

namespace dwe::rhi::diagnosis {

// Collects the reasons of one diagnosis.
class ReasonBuilder {
public:
  explicit ReasonBuilder(const SystemFacts& facts) : facts_(&facts) {}

  Reason& add(std::string_view code, Severity severity, Fix fix);
  // Adds the parameters naming the device at index.
  Reason& about(Reason& reason, std::size_t index) const;
  std::vector<Reason> take() { return std::move(reasons_); }
  [[nodiscard]] bool has(std::string_view code) const;

private:
  const SystemFacts* facts_;
  std::vector<Reason> reasons_;
};

} // namespace dwe::rhi::diagnosis
