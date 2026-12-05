#include "dialogue/DialogueTicks.hpp"

#include <CoreLog.hpp>

#include <utility>

#include "dialogue_messages.hpp"

namespace dwe::game::story::dialogue {

namespace msg = dialogue_messages;

namespace {

// The row of one of the `count` options; nothing for none.
std::optional<std::int64_t> optionAt(std::optional<std::int64_t> row, std::int64_t count) {
  return row && *row >= 0 && *row < count ? row : std::nullopt;
}

} // namespace

void DialogueTicks::press(DialogueKeys pressed, bool confirmHeld) {
  latched_.confirm = latched_.confirm || pressed.confirm;
  latched_.cancel = latched_.cancel || pressed.cancel;
  latched_.up = latched_.up || pressed.up;
  latched_.down = latched_.down || pressed.down;
  if (pressed.pointed) {
    latched_.pointed = pressed.pointed;
  }
  if (pressed.clicked) {
    latched_.clicked = pressed.clicked;
  }
  confirmHeld_ = confirmHeld;
}

DialogueInput DialogueTicks::input() const {
  const PageState& page = state_->page;
  if (!output_->boxOpen(state_->textbox) || !page.onShow) {
    return DialogueInput::None;
  }
  switch (page.waiting) {
  case Waiting::None:
    return DialogueInput::None;
  case Waiting::Selection:
    return DialogueInput::Selection;
  case Waiting::Page:
    break;
  }
  // tickBox: the sized box reads the player whatever the mode; the speech box only in its confirm
  // mode.
  return state_->textbox.box->kind == BoxKind::Sized || state_->speech.mode == TextboxMode::Confirm
             ? DialogueInput::Page
             : DialogueInput::None;
}

void DialogueTicks::frameBegan() {
  const DialogueKeys keys = std::exchange(latched_, DialogueKeys{});
  TextboxState& textbox = state_->textbox;
  if (std::exchange(textbox.closeAfterPage, false)) {
    core::logDebug("{}", msg::PortSizedClosed);
    textbox.box.reset();
    output_->publish(*state_);
  }
  // script_textbox.c: tickTextboxHandling counts the timed mode down before the boxes tick.
  if (state_->speech.timedFrames > 0) {
    --state_->speech.timedFrames;
  }
  if (!textbox.box) {
    return;
  }
  if (output_->boxOpen(textbox)) {
    tickBox(keys);
    return;
  }
  ++textbox.box->openingFrame;
  if (output_->boxOpen(textbox)) {
    core::logDebug("{}", msg::formatMessage(msg::PortBoxOpen, output_->rules().openFrames));
  }
  output_->publish(*state_);
}

void DialogueTicks::closeAll() {
  TextboxState& textbox = state_->textbox;
  PageState& page = state_->page;
  core::logDebug("{}", msg::formatMessage(msg::PortCloseAll, textbox.box.has_value()));
  textbox.box.reset();
  page.waiting = Waiting::None;
  page.result.reset();
  page.onShow = false;
  textbox.closeAfterPage = false;
  textbox.skipPages = false;
  page.shownText.clear();
  page.shownSpeaker = {};
  output_->publish(*state_);
}

void DialogueTicks::tickBox(const DialogueKeys& keys) {
  PageState& page = state_->page;
  std::optional<Box>& box = state_->textbox.box;
  if (page.waiting == Waiting::None || !box) {
    return;
  }
  // script_textbox.c: flipIdleTextboxPage turns to the new page; that frame reads no input.
  if (!page.onShow) {
    page.onShow = true;
    ++page.pagesShown;
    page.shownText = page.pendingText;
    page.shownSpeaker = page.pendingSpeaker;
    core::logDebug("{}", msg::formatMessage(msg::PortPageShown, page.shownText));
    output_->publish(*state_);
    return;
  }
  if (box->freshGuard) {
    if (confirmHeld_) {
      return;
    }
    box->freshGuard = false;
  }
  if (page.waiting == Waiting::Selection) {
    tickSelection(keys);
  } else if (box->kind == BoxKind::Sized) {
    tickSizedPage(keys);
  } else {
    tickPage(keys);
  }
}

void DialogueTicks::tickPage(const DialogueKeys& keys) {
  const SpeechState& speech = state_->speech;
  switch (speech.mode) {
  case TextboxMode::Confirm:
    if (!keys.confirm) {
      return;
    }
    output_->play(output_->rules().advanceSound);
    break;
  case TextboxMode::Timed:
    if (speech.timedFrames != 0) {
      return;
    }
    break;
  case TextboxMode::Auto:
    break;
  }
  core::logDebug("{}", msg::formatMessage(msg::PortPageDone, std::to_underlying(speech.mode)));
  finish(ResumeValue{});
}

void DialogueTicks::tickSizedPage(const DialogueKeys& keys) {
  // script_textbox.c: tickCustomSizedTextbox reads the player whatever the mode.
  TextboxState& textbox = state_->textbox;
  if (keys.confirm) {
    core::logDebug("{}", msg::formatMessage(msg::PortSizedPageDone, "confirmed"));
    output_->play(output_->rules().advanceSound);
    finish(ResumeValue{});
    textbox.closeAfterPage = true;
    return;
  }
  if (keys.cancel) {
    // The original shows the pages that follow at once and closes the box.
    core::logDebug("{}", msg::formatMessage(msg::PortSizedPageDone, "skipped"));
    textbox.skipPages = true;
    textbox.box.reset();
    output_->play(output_->rules().cancelSound);
    finish(ResumeValue{});
  }
}

void DialogueTicks::tickSelection(const DialogueKeys& keys) {
  if (pickOption(keys)) {
    return;
  }
  if (keys.cancel) {
    cancelSelection();
    return;
  }
  PageState& page = state_->page;
  if (keys.up) {
    page.cursor = page.cursor == 0 ? page.optionCount - 1 : page.cursor - 1;
  } else if (keys.down) {
    page.cursor = page.cursor + 1 == page.optionCount ? 0 : page.cursor + 1;
  } else {
    // The engine's hover: the cursor follows the pointer onto an option, silently.
    if (const auto pointed = optionAt(keys.pointed, page.optionCount);
        pointed && *pointed != page.cursor) {
      page.cursor = *pointed;
      core::logDebug("[dialogue] the pointer is on option {} of {}", page.cursor, page.optionCount);
      output_->publish(*state_);
    }
    return;
  }
  core::logDebug("{}", msg::formatMessage(msg::PortCursor, page.cursor, page.optionCount));
  output_->play(output_->rules().cursorSound);
  output_->publish(*state_);
}

bool DialogueTicks::pickOption(const DialogueKeys& keys) {
  PageState& page = state_->page;
  // The engine's pointer: a click on an option picks it (as confirm on it would).
  if (const auto clicked = optionAt(keys.clicked, page.optionCount); clicked && !keys.confirm) {
    page.cursor = *clicked;
    core::logDebug("[dialogue] the pointer clicked option {} of {}", page.cursor, page.optionCount);
  } else if (keys.confirm) {
    core::logDebug("{}", msg::formatMessage(msg::PortSelectionDone, page.cursor, page.optionCount));
  } else {
    return false;
  }
  output_->play(output_->rules().advanceSound);
  finish(ResumeValue{page.cursor});
  return true;
}

void DialogueTicks::cancelSelection() {
  const DialogueRules& rules = output_->rules();
  const std::int64_t count = state_->page.optionCount;
  const auto locked = story_->trigger(rules.noCancelTrigger);
  if (!locked) {
    core::logError("{}", msg::formatMessage(msg::PortTriggerFailed, rules.noCancelTrigger,
                                            locked.error().message));
  }
  if (locked.value_or(false)) {
    core::logDebug("{}", msg::formatMessage(msg::PortSelectionRefused, rules.noCancelTrigger));
    output_->play(rules.refusedSound);
    return;
  }
  // The script goes past its options, as Lua's last branch (count) does.
  core::logDebug("{}", msg::formatMessage(msg::PortSelectionDone, count, count));
  output_->play(rules.cancelSound);
  finish(ResumeValue{count});
}

void DialogueTicks::finish(ResumeValue value) {
  state_->page.result = value;
  state_->page.waiting = Waiting::None;
  output_->publish(*state_);
}

} // namespace dwe::game::story::dialogue
