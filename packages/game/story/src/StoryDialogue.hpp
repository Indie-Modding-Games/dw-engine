#pragma once

#include <SectionHost.hpp>
#include <StoryFrameSystems.hpp>
#include <StoryPorts.hpp>

#include <cstdint>
#include <optional>

#include "dialogue/DialogueOrders.hpp"
#include "dialogue/DialogueOutput.hpp"
#include "dialogue/DialogueScenePort.hpp"
#include "dialogue/DialogueState.hpp"
#include "dialogue/DialogueTicks.hpp"
#include "dialogue/DialogueView.hpp"

// The story's textboxes: the speech box with its speaker's name, the box of a set size, pages that
// wait for the player, and the choices of a selection (script_textbox.c, script_value.c:
// getSpeakerName, ui.c: the boxes' opening). The model keeps the original's flow and timing; how a
// box looks is the UI's.
namespace dwe::game::story {

class Dialogue final : public WaitSource, public ScriptFrameListener {
public:
  Dialogue(StoryStatePort& state, DialogueScenePort& scene, DialogueRules rules);

  void setRules(DialogueRules rules) { output_.setRules(rules); }
  [[nodiscard]] const DialogueRules& rules() const { return output_.rules(); }
  // Where the sounds play; nullptr for silence.
  void bindSound(SoundPort* sound) { output_.bindSound(sound); }

  // The script orders that open the boxes and show their pages.
  [[nodiscard]] dialogue::DialogueOrders& orders() { return orders_; }

  // What was pressed in an engine tick, and whether confirm is held; kept until the next frame of
  // the original.
  void press(DialogueKeys pressed, bool confirmHeld) { ticks_.press(pressed, confirmHeld); }

  [[nodiscard]] const DialogueView& view() const { return output_.view(); }
  // What the boxes take from the player now; the keys of press() count only then.
  [[nodiscard]] DialogueInput input() const { return ticks_.input(); }
  // The options of the selection on show; 0 without one.
  [[nodiscard]] std::int64_t optionCount() const {
    return input() == DialogueInput::Selection ? state_.page.optionCount : 0;
  }
  // How many pages the boxes have turned to so far: one more for each page shown.
  [[nodiscard]] std::uint32_t pagesShown() const { return state_.page.pagesShown; }

  std::optional<ResumeValue> poll() override;
  void scriptStarted() override;
  void frameBegan() override;
  void scriptStopped() override;

private:
  dialogue::DialogueState state_;
  dialogue::DialogueOutput output_;
  dialogue::DialogueOrders orders_;
  dialogue::DialogueTicks ticks_;
};

} // namespace dwe::game::story
