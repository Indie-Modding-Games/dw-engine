#pragma once

#include <StoryFrameSystems.hpp>
#include <StoryPorts.hpp>

#include <cstdint>
#include <vector>

// What the script flow starts from, the rules it keeps and the ports it changes outside the runner.
namespace dwe::game::story {

// What started a script. The original marks the map's chain and talking as events
// (script_interp.c: callScriptSection); a cell, the toilet and the systems' sections are not. An
// event's map change shows no map name unless a script asks (consumeMapChangeShowName). A cell is
// no event, but like a talk it may name a section the map's script lacks, which ends at once.
enum class SectionSource : std::uint8_t {
  Plain,
  Event,
  Cell,
};

// The game rules of the script flow, from the ruleset's story section.
struct StoryFlowRules {
  // While a script holds the player still the runner keeps frozenValue in frozenVariable, and it
  // puts back the variable's value from the start of the script when the script ends or changes
  // the map (script_interp.c: scriptPauseGame, tickScript).
  std::int64_t frozenVariable = 0;
  std::int64_t frozenValue = 0;
  // Every freeze clears this trigger, which keeps a talk's two sides from turning to each other.
  std::int64_t talkFacingTrigger = 0;
  // Whether a script's map change shows the new map's name: the variable says by event (no name
  // for an event), always or never, and goes back to by event; any other value keeps the last
  // choice (script_interp.c: consumeMapChangeShowName).
  std::int64_t showNameVariable = 0;
  std::int64_t showNameByEvent = 0;
  std::int64_t showNameAlways = 0;
  std::int64_t showNameNever = 0;
};

// What the script flow changes outside the runner. Without a port the runner leaves that part
// alone, as the tests of the bare flow need.
struct StoryFlowPorts {
  StoryStatePort* state = nullptr;
  FieldControlPort* control = nullptr;
  MapChangePort* mapChange = nullptr;
  // What ticks inside the story's frame, in this order (script_interp.c: tickScript).
  // NOLINTNEXTLINE(readability-redundant-member-init): the default lets designated initializers leave it out.
  std::vector<ScriptFrameSystem*> frameSystems = {};
};

} // namespace dwe::game::story
