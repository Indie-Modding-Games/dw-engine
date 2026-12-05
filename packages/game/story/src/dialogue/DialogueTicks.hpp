#pragma once

#include <SectionHost.hpp>
#include <StoryPorts.hpp>

#include "dialogue/DialogueOutput.hpp"
#include "dialogue/DialogueState.hpp"

namespace dwe::game::story::dialogue {

// The textboxes' frames: a box grows open, its page turns, and the player's keys confirm, skip or
// pick (script_textbox.c: tickTextboxHandling and its tick functions).
class DialogueTicks {
public:
  // All must outlive the ticks; `story` answers the trigger that locks a selection's cancel.
  DialogueTicks(DialogueState& state, DialogueOutput& output, StoryStatePort& story)
      : state_{&state}, output_{&output}, story_{&story} {}

  // What was pressed in an engine tick, and whether confirm is held; kept until the next frame of
  // the original.
  void press(DialogueKeys pressed, bool confirmHeld);
  // What the boxes take from the player now; the keys of press() count only then.
  [[nodiscard]] DialogueInput input() const;
  // A frame of the original while a script runs.
  void frameBegan();
  // The script stopped: every box closes.
  void closeAll();

private:
  void tickBox(const DialogueKeys& keys);
  void tickPage(const DialogueKeys& keys);
  void tickSizedPage(const DialogueKeys& keys);
  void tickSelection(const DialogueKeys& keys);
  // A click or a confirm picks an option; true when one was picked.
  bool pickOption(const DialogueKeys& keys);
  // A cancel leaves the options, unless the trigger locks them.
  void cancelSelection();
  void finish(ResumeValue value);

  DialogueState* state_;
  DialogueOutput* output_;
  StoryStatePort* story_;
  DialogueKeys latched_;
  bool confirmHeld_ = false;
};

} // namespace dwe::game::story::dialogue
