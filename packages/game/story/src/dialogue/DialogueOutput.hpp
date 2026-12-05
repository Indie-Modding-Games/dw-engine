#pragma once

#include <StoryPorts.hpp>

#include "dialogue/DialogueState.hpp"
#include "dialogue/DialogueView.hpp"

namespace dwe::game::story::dialogue {

// What the textboxes give the outside: their rules, their sounds and the view the UI draws.
class DialogueOutput {
public:
  explicit DialogueOutput(DialogueRules rules) : rules_{rules} {}

  void setRules(DialogueRules rules) { rules_ = rules; }
  [[nodiscard]] const DialogueRules& rules() const { return rules_; }
  // Where the sounds play; nullptr for silence.
  void bindSound(SoundPort* sound) { sound_ = sound; }
  void play(const DialogueSound& sound) const;
  // Whether the box is open and done growing.
  [[nodiscard]] bool boxOpen(const TextboxState& textbox) const;
  // Shows `state`; a view that changed counts one more revision.
  void publish(const DialogueState& state);
  [[nodiscard]] const DialogueView& view() const { return view_; }

private:
  DialogueRules rules_;
  SoundPort* sound_ = nullptr;
  DialogueView view_;
};

} // namespace dwe::game::story::dialogue
