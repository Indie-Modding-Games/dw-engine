#pragma once

#include <CoreError.hpp>
#include <SectionHost.hpp>
#include <StoryFrameSystems.hpp>
#include <StoryPorts.hpp>

#include <cstdint>
#include <optional>

#include "runner/MapScript.hpp"
#include "runner/RunnerParts.hpp"
#include "runner/ScriptAudience.hpp"
#include "runner/SectionStack.hpp"
#include "runner/StoryFlowRules.hpp"

// The one interpreter of the story (apps/docs/architecture/story-interpreter.md, "El runtime"): it
// runs one script at a time, a frame of the original every few engine ticks, and resumes the
// running section once a frame unless it waits, as script_interp.c: tickScript does.
namespace dwe::game::story {

// When a requested section runs its first order.
enum class StartTiming : std::uint8_t {
  // At the next frame of the original: the story runs before the field, so a section the field asks
  // for begins in
  // the frame after (main.c: gameLoop).
  NextFrame,
  // At once, inside the request (script_interp.c: runMapHeadScript).
  Now,
};

// What became of a request.
enum class RequestOutcome : std::uint8_t {
  Accepted,
  // Another script was running or about to start: the original drops the request (tamer.c:
  // checkMapInteraction).
  Dropped,
};

class StoryRunner {
public:
  // ticksPerFrame: engine ticks per frame of the original, from the ruleset.
  static core::Result<StoryRunner> create(SectionHost& host, std::uint32_t ticksPerFrame,
                                          StoryFlowPorts ports = {}, StoryFlowRules rules = {});

  // Asks for a section to run.
  RequestOutcome request(SectionRef section, StartTiming timing,
                         SectionSource source = SectionSource::Plain);
  // Asks for a section of the map's script (set_script), as the field does for an NPC
  // (tamer.c: checkMapInteraction, callScriptSection(CURRENT_SCRIPT_ID, ...)). Dropped while the
  // map has no script.
  RequestOutcome requestMapSection(std::uint16_t section, StartTiming timing,
                                   SectionSource source = SectionSource::Plain);
  // One engine tick: runs a frame of the original every ticksPerFrame ticks.
  void tick();
  // Whether the next tick() runs a frame of the original.
  [[nodiscard]] bool frameRunsNextTick() const { return parts_.clock.runsNextTick(); }

  // The player is on a new map: walked there, loaded a save or ended a script's map change. Runs
  // the map's map-head section at once, over whatever ran (map.c: changeMap); after a script's map
  // change the script goes on in the same frame (map.c: scriptTickChangeMap).
  void enterMap(std::int32_t map);
  // The field did not play the script's map change (the story lock keeps the map closed): the
  // arrival section the change left belongs to the other map's script and is dropped, so that
  // enterMap with the map the player is on ends the script there.
  void dropMapChangeArrival();
  // The field took a script's warp_to on its own (field/script_warps: free exploration, or a map
  // whose cells the story does not run): the next enterMap ends that change as the warp_to would,
  // running the arrival section `section` of the new map's script after its map head. A script's
  // own map change underway keeps its arrival.
  void arriveWith(std::uint16_t section);

  // set_script: the map's script is `script`; once the section ends, the script's map-entry section
  // runs. The map was loaded by whoever entered it.
  core::Result<void> setScript(std::int64_t script, std::int64_t map);
  // section_on_exit: once the script ends, `section` of the map's script runs the next frame
  // (NoArrivalSection: none).
  core::Result<void> sectionOnExit(std::int64_t section);
  // Holds the player still for the script (script_interp.c: scriptPauseGame).
  void freezeWorld();
  // Ends the running script at once, as its end would (its boxes close, the world moves again),
  // with nothing it left waiting run after it. Not during a script's map change.
  void endScript();
  // The value the frozen variable goes back to when the script ends: routine 25 sets it
  // (script_interp.c: scriptInstruction64to7E, MAIN_D_80134FE7).
  void setVariableAtStart(std::int64_t value) { parts_.variables.setAtStart(value); }

  // Whether a script is running or about to start.
  [[nodiscard]] bool busy() const { return parts_.busy(); }
  // The section of the map's script the script stack runs once the current section ends: a map
  // change's arrival section while the map's entry section runs (map.c: scriptTickChangeMap), if
  // any.
  [[nodiscard]] std::optional<std::uint16_t> arrivalAhead() const {
    return parts_.continuations.arrivalAhead();
  }
  // The map's script set_script set up (ACTIVE_MAP_SCRIPT) and the map it is for.
  [[nodiscard]] const runner::MapScript& map() const { return parts_.map; }
  // The sections now running, the first one requested first, and where each stands in its code.
  [[nodiscard]] const runner::SectionStack& sections() const { return parts_.stack; }
  // Who is told how the script runs.
  [[nodiscard]] runner::ScriptAudience& listeners() { return parts_.audience; }

private:
  StoryRunner(SectionHost& host, std::uint32_t ticksPerFrame, StoryFlowPorts ports,
              StoryFlowRules rules);

  runner::RunnerParts parts_;
};

} // namespace dwe::game::story
