#pragma once

#include <StoryPorts.hpp>

#include <optional>

#include "runner/FlowVariables.hpp"
#include "runner/FrameClock.hpp"
#include "runner/MapScript.hpp"
#include "runner/PlayerHold.hpp"
#include "runner/ScriptAudience.hpp"
#include "runner/ScriptContinuations.hpp"
#include "runner/SectionStack.hpp"
#include "runner/SectionWait.hpp"

namespace dwe::game::story::runner {

// A section asked to start at the next frame.
struct PendingSection {
  SectionRef ref;
  SectionSource source = SectionSource::Plain;
};

// The runner's state, by concern; the flows run the scripts over it.
struct RunnerParts {
  FrameClock clock;
  SectionStack stack;
  SectionWait wait;
  ScriptContinuations continuations;
  MapScript map;
  PlayerHold hold;
  FlowVariables variables;
  ScriptAudience audience;
  MapChangePort* mapChange = nullptr;
  std::optional<PendingSection> pending;
  // A script's map change is under way.
  bool changingMap = false;

  // Whether a script is running or about to start.
  [[nodiscard]] bool busy() const {
    return pending.has_value() || !stack.empty() || continuations.continuing() || changingMap;
  }
};

} // namespace dwe::game::story::runner
