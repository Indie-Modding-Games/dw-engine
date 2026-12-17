#pragma once

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <string_view>

#include "base_pack.hpp"

namespace dwe::dwx::testing {

// The report of the run on the file with this volume path; the running case fails when there is
// none.
inline const FileReport& reportOf(const ExtractionRun& run, std::string_view path) {
  const auto found =
      std::ranges::find(run.files, path, [](const FileReport& report) { return report.file.path; });
  REQUIRE(found != run.files.end());
  return *found;
}

// Whether one of the report's notes says this.
inline bool hasNote(const FileReport& report, std::string_view text) {
  return std::ranges::any_of(report.notes,
                             [text](const std::string& note) { return note.contains(text); });
}

} // namespace dwe::dwx::testing
