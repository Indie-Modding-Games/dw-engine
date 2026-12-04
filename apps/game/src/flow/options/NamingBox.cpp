#include "flow/options/NamingBox.hpp"

#include <dwe/core/log.hpp>

#include <cstdint>
#include <utility>

#include "story/commands/StoryCommands.hpp"

namespace dwe::app {

namespace {

bool takeTyping(NamingEditor& editor, NamingKeys& keys) {
  const std::string typed = std::exchange(keys.typed, {});
  const bool enter = std::exchange(keys.enter, false);
  for (const std::string& letter : namingLettersOf(typed)) {
    if (!editor.grid().knows(letter)) {
      editor.refuse();
      continue;
    }
    keys.typing = true;
    editor.write(letter);
  }
  return enter && keys.typing && editor.accept();
}

bool takeAsked(NamingEditor& editor, const NamingKeys::Asked& asked) {
  for (const std::string& letter : namingLettersOf(asked.text)) {
    if (!editor.grid().knows(letter)) {
      editor.refuse();
      continue;
    }
    editor.write(letter);
  }
  for (std::size_t erase = 0; erase < asked.erases; ++erase) {
    editor.deleteLast();
  }
  return asked.accept && editor.accept();
}

// The engine's pointer: it takes the cursor to the cell or button it moves over or clicks, and a
// click on a page arrow turns the page. True once it turned one.
bool point(NamingEditor& editor, NamingKeys& keys, const input::InputState& input,
           std::optional<NamingSpot>& spot) {
  const bool clicked = input.wasClicked("confirm");
  const auto pointer = input.pointer();
  if (pointer && (clicked || input.pointerMoved())) {
    spot = editor.grid().spotAt({pointer->x, pointer->y});
  }
  if (spot) {
    editor.cursor().place(*spot);
    keys.typing = false;
    return false;
  }
  const std::optional<int> arrow =
      clicked && pointer ? editor.grid().arrowAt({pointer->x, pointer->y}) : std::nullopt;
  if (arrow) {
    editor.turnPage(*arrow);
  }
  return arrow.has_value();
}

bool pressButtons(NamingEditor& editor, NamingKeys& keys, const NamingRules& rules,
                  const input::InputState& input) {
  // tickNamingBox: the square (`extra`) clears the whole name before anything else.
  if (input.wasPressed("extra")) {
    editor.clear();
    return false;
  }
  std::optional<NamingSpot> spot;
  if (point(editor, keys, input, spot)) {
    return false;
  }
  if (input.wasPressed("tab_next") || input.wasPressed("tab_previous")) {
    editor.turnPage(input.wasPressed("tab_next") ? 1 : -1);
    return false;
  }
  if (input.wasPressedByKeyOrPad("confirm") || (input.wasClicked("confirm") && spot)) {
    return editor.confirm();
  }
  if (input.wasPressed("alt")) {
    editor.goTo(NamingButton::Back); // tickNamingBox: the circle (ALT_BUTTON) puts it on Back
  } else if (input.wasPressed("cancel")) {
    editor.deleteLast();
  } else if (input.wasPressed("pause") || input.wasPressed("menu")) {
    editor.goTo(NamingButton::Ok); // tickNamingBox: Start puts the cursor on OK
  } else {
    const std::uint64_t delay =
        static_cast<std::uint64_t>(rules.repeatDelayFrames) * rules.frameTicks;
    const std::uint64_t period = static_cast<std::uint64_t>(rules.repeatFrames) * rules.frameTicks;
    if (const auto action = editor.cursor().repeat(input, delay, period)) {
      keys.typing = false;
      editor.move(*action);
    }
  }
  return false;
}

} // namespace

NamingBox::NamingBox(ui::Ui& ui, NamingRules rules, SceneSounds sounds)
    : ui_(&ui), setup_{.rules = std::move(rules), .sounds = sounds}, editor_(ui, setup_) {
  setup_.length = setup_.rules.length;
}

void NamingBox::setLongNames(bool on) {
  setup_.length = nameLength(setup_.rules, on);
}

NamingBox::~NamingBox() {
  close();
}

void NamingBox::open(NameTarget target, std::string_view name) {
  setup_.target = target;
  editor_.open(name);
  keys_ = {};
  setup_.open = true;
  editor_.publish();
  ui_->show(NamingBoxDocument);
}

void NamingBox::close() {
  if (setup_.open) {
    setup_.open = false;
    ui_->hide(NamingBoxDocument);
  }
}

void NamingBox::type(std::string_view text, bool enter) {
  if (!setup_.open) {
    return;
  }
  keys_.typed += text;
  keys_.enter = keys_.enter || enter;
}

std::string NamingBox::name() const {
  return editor_.name();
}

bool NamingBox::handle(const ui::UiCommand& command) {
  if (!setup_.open) {
    return false;
  }
  const std::optional<NamingAsk> ask = namingAskOf(command);
  if (!ask) {
    if (command.name == NamingWriteCommand) {
      core::logWarning("naming box: {} takes a text", command.name);
      return true;
    }
    return false;
  }
  NamingKeys::Asked& asked = keys_.asked ? *keys_.asked : keys_.asked.emplace();
  asked.text += ask->text;
  asked.erases += ask->erase ? 1U : 0U;
  asked.accept = asked.accept || ask->accept;
  return true;
}

bool NamingBox::press(const input::InputState& input) {
  if (!setup_.open) {
    return false;
  }
  bool taken = false;
  if (keys_.asked) {
    taken = takeAsked(editor_, *std::exchange(keys_.asked, std::nullopt));
    editor_.cursor().release();
  } else if (!keys_.typed.empty() || (keys_.enter && keys_.typing)) {
    // The keyboard's text comes first: its keys are also the movement and confirm actions.
    taken = takeTyping(editor_, keys_);
    editor_.cursor().release();
  } else {
    keys_.enter = false;
    taken = pressButtons(editor_, keys_, setup_.rules, input);
  }
  editor_.publish();
  return taken;
}

} // namespace dwe::app
