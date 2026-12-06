#pragma once

#include <SectionHost.hpp>

#include <optional>
#include <string_view>

#include "runner/RunnerParts.hpp"

namespace dwe::game::story::runner {

// Runs the sections of the running script until they wait or leave (script_interp.c: tickScript's
// order loop): follows their waits, jumps and returns.
class SectionFlow {
public:
  // The parts must outlive the flow.
  explicit SectionFlow(RunnerParts& parts) : parts_{&parts} {}

  // Resumes the top section with `value`, and the sections it leaves to, until one waits.
  void run(ResumeValue value);

private:
  // Handles how the top section left a resume; the value to resume with when the script goes on
  // now.
  std::optional<ResumeValue> follow(const SectionStep& step);
  std::optional<ResumeValue> follow(const Wait& wait);
  std::optional<ResumeValue> fail(std::string_view message);

  RunnerParts* parts_;
};

} // namespace dwe::game::story::runner
