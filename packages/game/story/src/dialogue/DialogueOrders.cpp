#include "dialogue/DialogueOrders.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <format>
#include <string>
#include <string_view>
#include <utility>

#include "dialogue_messages.hpp"

namespace dwe::game::story::dialogue {

namespace msg = dialogue_messages;

namespace {

// The point a box grows from, for the log.
std::string pointText(const std::optional<WorldPoint>& point) {
  return point ? std::format("({}, {}, {})", point->x, point->y, point->z) : std::string{"none"};
}

std::string_view kindText(BoxKind kind) {
  return kind == BoxKind::Speech ? "speech" : "sized";
}

} // namespace

void DialogueOrders::setOwner(std::int64_t owner) {
  SpeechState& speech = state_->speech;
  const bool open = output_->boxOpen(state_->textbox);
  core::logDebug("{}", msg::formatMessage(msg::PortSetOwner, owner, speech.owner, open));
  speech.namesHidden = false;
  // script_interp.c:775: a box that is not open yet is always set up again, even for the same
  // speaker.
  if (!open) {
    speech.owner = owner - 1;
  }
  if (speech.owner == owner) {
    core::logDebug("{}", msg::formatMessage(msg::PortOwnerKept, owner));
    return;
  }
  speech.owner = owner;
  scene_->freeze(owner);
  openSpeechBox(owner);
}

Wait DialogueOrders::showText(std::string text) {
  const SpeechState& speech = state_->speech;
  const std::int64_t speaker = speech.namesHidden ? NoSpeaker : speech.owner;
  core::logDebug("{}", msg::formatMessage(msg::PortShowText, text, speaker));
  if (!ensureBox(text)) {
    core::logDebug("{}", msg::formatMessage(msg::PortSkipPage, text));
    state_->page.result = ResumeValue{};
    return SourceWait{.source = source_};
  }
  startPage(std::move(text), speaker, Waiting::Page);
  return SourceWait{.source = source_};
}

core::Result<Wait> DialogueOrders::showSelection(std::string text, std::int64_t count) {
  if (count < 1) {
    return core::fail(msg::formatMessage(msg::NoOptions, count));
  }
  core::logDebug("{}",
                 msg::formatMessage(msg::PortShowSelection, text, count, state_->speech.owner));
  // script_interp.c:706: a selection names its speaker even after set_textbox_size.
  state_->speech.namesHidden = false;
  state_->page.optionCount = count;
  state_->page.cursor = 0;
  if (!ensureBox(text)) {
    core::logDebug("{}", msg::formatMessage(msg::PortSkipPage, text));
    state_->page.result = ResumeValue{count};
    return SourceWait{.source = source_};
  }
  startPage(std::move(text), state_->speech.owner, Waiting::Selection);
  return SourceWait{.source = source_};
}

core::Result<void> DialogueOrders::setMode(std::int64_t mode, std::int64_t frames) {
  core::logDebug("{}", msg::formatMessage(msg::PortSetMode, mode, frames));
  if (std::cmp_less(mode, std::to_underlying(TextboxMode::Confirm)) ||
      std::cmp_greater(mode, std::to_underlying(TextboxMode::Timed))) {
    return core::fail(msg::formatMessage(msg::NoSuchMode, mode));
  }
  SpeechState& speech = state_->speech;
  speech.mode = static_cast<TextboxMode>(mode);
  // The frames count only for the timed mode, from this order on (script_interp.c:1967).
  if (speech.mode == TextboxMode::Timed) {
    speech.timedFrames = std::max<std::int64_t>(frames, 0);
  }
  output_->publish(*state_);
  return {};
}

core::Result<void> DialogueOrders::setSizedBox(std::int64_t origin, std::int64_t columns,
                                               std::int64_t rows) {
  core::logDebug("{}", msg::formatMessage(msg::PortSizedBox, origin, columns, rows));
  if (columns < 1 || rows < 1) {
    return core::fail(msg::formatMessage(msg::NoRoom, columns, rows));
  }
  scene_->freeze(NoSpeaker);
  state_->speech.namesHidden = true;
  Box box;
  box.kind = BoxKind::Sized;
  box.columns = columns;
  box.rows = rows;
  growFrom(box, origin);
  openBox(box);
  return {};
}

void DialogueOrders::setOrigin(WorldPoint point) {
  core::logDebug("{}", msg::formatMessage(msg::PortSetOrigin, point.x, point.y, point.z));
  state_->textbox.nextOrigin = point;
}

FrameWait DialogueOrders::closeBox(std::int64_t box) {
  TextboxState& textbox = state_->textbox;
  core::logDebug("{}", msg::formatMessage(msg::PortCloseBox, box, textbox.box.has_value()));
  if (box != 0) {
    // The other boxes belong to the systems' menus, which close their own.
    core::logDebug("{}", msg::formatMessage(msg::PortNoStoryBox, box));
  } else {
    textbox.box.reset();
    textbox.closeAfterPage = false;
    output_->publish(*state_);
  }
  // script_interp.c:840: the order yields until the next frame.
  return FrameWait{.frames = 1, .result = {}};
}

void DialogueOrders::growFrom(Box& box, std::int64_t origin) {
  if (origin == NoSpeaker) {
    return;
  }
  if (TextboxState& textbox = state_->textbox; textbox.nextOrigin) {
    box.originPoint = std::exchange(textbox.nextOrigin, std::nullopt);
  } else if (scene_->onMap(origin)) {
    box.originCharacter = origin;
  }
}

void DialogueOrders::openBox(Box box) {
  const DialogueRules& rules = output_->rules();
  const bool grows = box.originCharacter.has_value() || box.originPoint.has_value();
  // ui.c: createAnimatedUIBox plays the opening sound; a box with nothing to grow from appears at
  // once and silently (createStaticUIBox).
  box.openingFrame = grows ? 0 : rules.openFrames;
  core::logDebug("{}", msg::formatMessage(msg::PortOpenBox, kindText(box.kind), box.columns,
                                          box.rows, box.originCharacter.value_or(-1),
                                          pointText(box.originPoint), box.openingFrame));
  if (grows) {
    output_->play(rules.openSound);
  }
  TextboxState& textbox = state_->textbox;
  textbox.box = box;
  textbox.skipPages = false;
  textbox.closeAfterPage = false;
  // script_textbox.c: registerTextbox clears the box's text.
  PageState& page = state_->page;
  page.shownText.clear();
  page.shownSpeaker = {};
  page.onShow = false;
  output_->publish(*state_);
}

void DialogueOrders::openSpeechBox(std::int64_t owner) {
  Box box;
  box.kind = BoxKind::Speech;
  box.columns = output_->rules().speechColumns;
  box.rows = output_->rules().speechRows;
  growFrom(box, owner);
  openBox(box);
}

bool DialogueOrders::ensureBox(std::string_view text) {
  const TextboxState& textbox = state_->textbox;
  if (textbox.box) {
    return true;
  }
  if (textbox.skipPages) {
    return false;
  }
  core::logDebug("{}", msg::formatMessage(msg::PortNoBox, text, state_->speech.owner));
  openSpeechBox(state_->speech.owner);
  return true;
}

void DialogueOrders::startPage(std::string text, std::int64_t speaker, Waiting waiting) {
  // Another page follows the sized box's confirmed one, in the same box.
  state_->textbox.closeAfterPage = false;
  PageState& page = state_->page;
  page.pendingText = std::move(text);
  page.pendingSpeaker = speakerOf(speaker);
  page.onShow = false;
  page.waiting = waiting;
  page.result.reset();
  output_->publish(*state_);
}

} // namespace dwe::game::story::dialogue
