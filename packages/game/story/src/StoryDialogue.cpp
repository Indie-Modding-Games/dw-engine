#include <CoreLog.hpp>
#include <StoryDialogue.hpp>

#include <utility>

#include "dialogue_messages.hpp"

namespace dwe::game::story {

namespace msg = dialogue_messages;

Dialogue::Dialogue(StoryStatePort& state, DialogueScenePort& scene, DialogueRules rules)
    : output_{rules}, orders_{state_, output_, scene, *this}, ticks_{state_, output_, state} {}

std::optional<ResumeValue> Dialogue::poll() {
  return std::exchange(state_.page.result, std::nullopt);
}

void Dialogue::scriptStarted() {
  core::logDebug("{}", msg::PortScriptStarted);
  // script_interp.c: callScriptSection: the speaker is the player and the boxes close on confirm
  // (TEXTBOX_CLOSE_MODE 0) whatever the last section left; its initializeTextbox (script_textbox.c:
  // 412) clears the timed mode's frames (AUTOCLOSE_FRAMES) with the boxes.
  state_.speech.owner = PlayerSpeaker;
  state_.speech.mode = TextboxMode::Confirm;
  state_.speech.timedFrames = 0;
}

void Dialogue::frameBegan() {
  ticks_.frameBegan();
}

void Dialogue::scriptStopped() {
  ticks_.closeAll();
}

} // namespace dwe::game::story
