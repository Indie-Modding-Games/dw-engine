#pragma once

#include <SectionHost.hpp>

#include <cstdint>
#include <optional>

#include "runner/RunnerParts.hpp"

namespace dwe::game::story::runner {

// Starts, goes on with and ends the story's scripts (script_interp.c: callScriptSection,
// tickScript, returnFromScriptFile; map.c: changeMap, scriptTickChangeMap).
class ScriptFlow {
public:
  // The parts must outlive the flow.
  explicit ScriptFlow(RunnerParts& parts) : parts_{&parts} {}

  // One frame of the original.
  void runFrame();
  void beginScript(SectionRef section, SectionSource source);
  // The player is on a new map: runs its map-head section over whatever ran.
  void enterMap(std::int32_t map);
  // Ends the running script at once, as its end would, with nothing it left waiting run after it.
  void endScript();
  // Holds the player still for the script (script_interp.c: scriptPauseGame).
  void freezeWorld();
  // The section changes the map: the script stops until the new map is in.
  void changeMap(const MapChangeWait& change);
  // The end of a section: runs the continuations, or ends the script when none is left. The value
  // to resume with when a section it opened goes on now.
  std::optional<ResumeValue> returnFromScript();

private:
  void startSection(SectionRef section);
  bool openMapEntrySection();
  void continueWith(const RunSection& next);
  void finishScript();
  void closeSections();

  RunnerParts* parts_;
};

} // namespace dwe::game::story::runner
