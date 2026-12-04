#pragma once

#include <ReferenceFallback.hpp>
#include <dwe/core/error.hpp>

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::modules {

struct LoadNote {
  Reference reference = Reference::Mod;
  LoadOutcome outcome = LoadOutcome::Disabled;
  std::string what;
  std::string why;
};

// Content the base game needs (D11): computed from its story, maps and rules, never removable.
struct Essential {
  std::string what;
  std::string why;
};

// What was pruned, turned off, replaced or kept while loading and why, with the written plan B of
// each reference (referenceFallbacks), for the launcher and the log. Each thing is noted once. Once
// keepWritten names a file, every note rewrites it, so the launcher always reads the last state.
class LoadReport {
public:
  // Notes `what` with its reference's plan B (fallbackOf).
  void add(Reference reference, std::string_view what, std::string_view why);
  // Two contents declare the same reference differently: the later one wins.
  void conflict(Reference reference, std::string_view what, std::string_view why);
  void essential(std::string_view what, std::string_view why);

  // Writes the report to `file` now and after each note; an empty path stops it.
  core::Result<void> keepWritten(std::filesystem::path file);

  [[nodiscard]] const std::vector<LoadNote>& notes() const { return notes_; }
  [[nodiscard]] const std::vector<Essential>& essentials() const { return essentials_; }
  [[nodiscard]] bool disabled(std::string_view what) const;
  [[nodiscard]] bool noted(Reference reference, std::string_view what) const;

private:
  void note(Reference reference, LoadOutcome outcome, std::string_view what, std::string_view why);
  void rewrite() const;

  std::vector<LoadNote> notes_;
  std::vector<Essential> essentials_;
  std::filesystem::path file_;
};

// Writes a report as YAML (format 2): `notes` (reference, kind, what, why, fallback) and
// `essentials` (what, why).
core::Result<void> writeLoadReport(const LoadReport& report, const std::filesystem::path& file);

} // namespace dwe::modules
