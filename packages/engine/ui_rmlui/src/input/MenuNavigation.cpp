#include "input/MenuNavigation.hpp"

#include <Ui.hpp>
#include <UiDocumentNames.hpp>

#include <RmlUi/Core/Input.h>

#include <optional>
#include <string_view>
#include <utility>

namespace dwe::ui {
namespace {

std::string_view actionName(NavCommand command) {
  const std::string_view action = actionOf(command);
  return action.starts_with("nav_") ? action.substr(4) : action;
}

std::optional<Rml::Input::KeyIdentifier> keyOf(NavCommand command) {
  switch (command) {
  case NavCommand::Up:
    return Rml::Input::KI_UP;
  case NavCommand::Down:
    return Rml::Input::KI_DOWN;
  case NavCommand::Left:
    return Rml::Input::KI_LEFT;
  case NavCommand::Right:
    return Rml::Input::KI_RIGHT;
  case NavCommand::Confirm:
    return Rml::Input::KI_RETURN;
  default:
    return std::nullopt;
  }
}

// As the original's menus (main_menu.c: tickMenuInput): confirm and cancel always sound, a move
// only when the cursor moved, and opening the menu is silent (main_menu.c: tickMainMenu). The
// battle's quick steps sound with their confirm, as the orders they stand for.
std::optional<UiCue> pressCue(NavCommand command) {
  switch (command) {
  case NavCommand::Confirm:
    return UiCue::Confirm;
  case NavCommand::Cancel:
  case NavCommand::Menu:
    return UiCue::Cancel;
  default:
    return std::nullopt;
  }
}

bool isDirection(NavCommand command) {
  return command == NavCommand::Up || command == NavCommand::Down || command == NavCommand::Left ||
         command == NavCommand::Right;
}

} // namespace

const input::ActionMap& MenuNavigation::actionMap() const {
  static const input::ActionMap defaults = input::defaultActionMap();
  return input != nullptr ? input->actionMap() : defaults;
}

void MenuNavigation::step(NavCommand command, Rml::Context& context, Documents& documents,
                          CommandQueue& queue) {
  Document* modal = documents.topModal();
  if (modal == nullptr) {
    if (command == NavCommand::Menu && !menuShut && documents.findScreen(menuDocument) != nullptr) {
      documents.show(menuDocument, true, {}, navigation);
      capturedThisTick = true;
    }
    return;
  }
  capturedThisTick = true;
  const bool sounds = !modal->element->HasAttribute(Rml::String{OwnSoundsAttribute});
  const std::optional<UiCue> pressed = pressCue(command);
  if (pressed && sounds) {
    queue.cue(*pressed);
  }
  if (modal->element->callHandler("on_action", std::string{actionName(command)})) {
    // The document moves its own cursor, so a move sounds whenever it takes one.
    if (!pressed && sounds) {
      queue.cue(UiCue::Move);
    }
    return;
  }
  if (auto key = keyOf(command)) {
    const Rml::Element* before = context.GetFocusElement();
    context.ProcessKeyDown(*key, 0);
    context.ProcessKeyUp(*key, 0);
    if (!pressed && sounds && context.GetFocusElement() != before) {
      queue.cue(UiCue::Move);
    }
  } else if (command == NavCommand::Cancel || command == NavCommand::Menu) {
    documents.hide(modal->element->name());
  }
  // A tab step that the document does not take does nothing: a page without tabs ignores it.
}

void MenuNavigation::tick(const input::InputState& state, double seconds, Rml::Context& context,
                          Documents& documents, CommandQueue& queue) {
  input = &state;
  capturedThisTick = false;
  if (state.devices().lastDevice() != device || state.devices().lastGamepadFamily() != family) {
    device = state.devices().lastDevice();
    family = state.devices().lastGamepadFamily();
    documents.forEachVisible(
        [](Document& document) { document.element->callHandler("on_device"); });
  }
  std::vector<NavCommand> steps = std::exchange(pendingSteps, {});
  navigation.tick(state, seconds, steps);
  if (directionsFree) {
    std::erase_if(steps, isDirection);
  }
  // Without a game menu to open (the title, a movie, a naming box), Start does what the
  // original's Start does there, the same as `menu`; in a game the app takes it to pause.
  if (menuDocument.empty() && state.wasPressed("pause") && !state.wasPressed("menu")) {
    steps.push_back(NavCommand::Menu);
  }
  for (const NavCommand command : steps) {
    step(command, context, documents, queue);
  }
  documents.forEachVisible(
      [seconds](Document& document) { document.element->callHandler("on_tick", seconds); });
}

} // namespace dwe::ui
