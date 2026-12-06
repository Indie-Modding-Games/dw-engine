#pragma once

#include <StoryPorts.hpp>

#include <cstdint>

#include "runner/StoryFlowRules.hpp"

namespace dwe::game::story::runner {

// The story variables the script flow keeps: the frozen variable and its value from the start of
// the script, the talk trigger and the map name's choice (script_interp.c: scriptPauseGame,
// tickScript, consumeMapChangeShowName).
class FlowVariables {
public:
  // Without a state the flow leaves the variables alone.
  FlowVariables(StoryStatePort* state, StoryFlowRules rules) : state_{state}, rules_{rules} {}

  [[nodiscard]] const StoryFlowRules& rules() const { return rules_; }
  // A script starts: the frozen variable's value is kept to put back when it ends.
  void begin() { variableAtStart_ = variable(rules_.frozenVariable); }
  [[nodiscard]] std::int64_t atStart() const { return variableAtStart_; }
  // The value the frozen variable goes back to: routine 25 sets it (script_interp.c:
  // scriptInstruction64to7E, MAIN_D_80134FE7).
  void setAtStart(std::int64_t value);
  // The player is held: the frozen variable takes the frozen value.
  void freeze() { setVariable(rules_.frozenVariable, rules_.frozenValue); }
  // The frozen variable takes back its value from the start of the script.
  void restore() { setVariable(rules_.frozenVariable, variableAtStart_); }
  // Whether the two sides of a talk turn to each other: the talk trigger is clear.
  [[nodiscard]] bool talkFacing() const;
  void clearTalkFacing();
  // Whether a script's map change shows the new map's name, for a script an event started or not.
  bool chooseShowName(bool event);

private:
  [[nodiscard]] std::int64_t variable(std::int64_t variable) const;
  // The state is the port's, not the flow's.
  void setVariable(std::int64_t variable, std::int64_t value) const;

  StoryStatePort* state_;
  StoryFlowRules rules_;
  std::int64_t variableAtStart_ = 0;
  bool showName_ = false;
};

} // namespace dwe::game::story::runner
