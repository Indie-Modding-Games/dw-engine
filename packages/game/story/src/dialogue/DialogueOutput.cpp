#include "dialogue/DialogueOutput.hpp"

#include <algorithm>
#include <utility>

namespace dwe::game::story::dialogue {

void DialogueOutput::play(const DialogueSound& sound) const {
  if (sound_ != nullptr) {
    sound_->playSound(sound.slot, sound.sound);
  }
}

bool DialogueOutput::boxOpen(const TextboxState& textbox) const {
  return textbox.box.has_value() && textbox.box->openingFrame >= rules_.openFrames;
}

void DialogueOutput::publish(const DialogueState& state) {
  DialogueView view;
  view.revision = view_.revision;
  if (const std::optional<Box>& box = state.textbox.box) {
    const PageState& page = state.page;
    view.open = true;
    view.kind = box->kind;
    view.columns = box->columns;
    view.rows = box->rows;
    view.originCharacter = box->originCharacter;
    view.originPoint = box->originPoint;
    view.openingFrame = std::min(box->openingFrame, rules_.openFrames);
    view.text = page.shownText;
    view.speaker = page.shownSpeaker;
    view.waitingForConfirm = page.onShow && page.waiting == Waiting::Page &&
                             box->kind == BoxKind::Speech &&
                             state.speech.mode == TextboxMode::Confirm;
    if (page.onShow && page.waiting == Waiting::Selection) {
      view.cursor = page.cursor;
    }
  }
  if (view == view_) {
    return;
  }
  ++view.revision;
  view_ = std::move(view);
}

} // namespace dwe::game::story::dialogue
