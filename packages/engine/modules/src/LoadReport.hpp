#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::modules {

// What became of something that could not load as it is (D11).
enum class LoadOutcome : std::uint8_t {
  // Left out because what it names is missing: an evolution edge to a removed species.
  Pruned,
  // Turned off: a mod that failed, or an optional feature that is absent and runs as its null
  // object.
  Disabled,
};

struct LoadNote {
  LoadOutcome outcome = LoadOutcome::Disabled;
  std::string what;
  std::string why;
};

// What was pruned or turned off while loading and why, for the launcher and the log. Each thing is
// noted once.
class LoadReport {
public:
  void prune(std::string_view what, std::string_view why);
  void disable(std::string_view what, std::string_view why);

  [[nodiscard]] const std::vector<LoadNote>& notes() const { return notes_; }
  [[nodiscard]] bool disabled(std::string_view what) const;

private:
  void note(LoadOutcome outcome, std::string_view what, std::string_view why);

  std::vector<LoadNote> notes_;
};

} // namespace dwe::modules
