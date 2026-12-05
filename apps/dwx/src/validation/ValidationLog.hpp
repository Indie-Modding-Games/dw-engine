#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>

#include "validate.hpp"

namespace dwe::dwx::validation {

// The report dwx validate builds: the checks add what they find and count what they checked.
class ValidationLog {
public:
  void add(std::string file, std::size_t line, std::size_t column, std::string message) {
    report_.problems.push_back(
        {.file = std::move(file), .line = line, .column = column, .message = std::move(message)});
  }

  void warn(ValidationProblem warning) { report_.warnings.push_back(std::move(warning)); }

  void countInventory(std::size_t packs, std::size_t assets) {
    report_.packs = packs;
    report_.assets = assets;
  }
  void countDocument() { ++report_.documents; }
  void countReference() { ++report_.references; }
  void countContract() { ++report_.contracts; }

  // The report with its problems and warnings sorted, each warning once.
  ValidationReport finish() {
    std::ranges::sort(report_.problems);
    std::ranges::sort(report_.warnings);
    const auto repeated = std::ranges::unique(report_.warnings);
    report_.warnings.erase(repeated.begin(), repeated.end());
    return std::move(report_);
  }

private:
  ValidationReport report_;
};

} // namespace dwe::dwx::validation
