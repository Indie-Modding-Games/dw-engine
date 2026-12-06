#include "story/commands/StoryCommands.hpp"

#include <cmath>
#include <variant>

namespace dwe::app {

namespace {

constexpr std::string_view NamingBoxScreen = "naming_box";
constexpr std::string_view DialogScreen = "dialog";

} // namespace

std::string_view storyInputName(StoryInput input) {
  switch (input) {
  case StoryInput::Page:
    return "page";
  case StoryInput::Choice:
    return "choice";
  case StoryInput::None:
    break;
  }
  return "";
}

StoryInput storyInputOf(game::story::DialogueInput input) {
  switch (input) {
  case game::story::DialogueInput::Page:
    return StoryInput::Page;
  case game::story::DialogueInput::Selection:
    return StoryInput::Choice;
  case game::story::DialogueInput::None:
    break;
  }
  return StoryInput::None;
}

std::optional<game::story::DialogueKeys> storyKeysOf(const StoryPress& press, StoryInput input,
                                                     std::int64_t options) {
  if (input == StoryInput::None) {
    return std::nullopt;
  }
  if (press.key == StoryKey::Advance) {
    return game::story::DialogueKeys{.confirm = true};
  }
  if (press.key == StoryKey::Cancel) {
    return game::story::DialogueKeys{.cancel = true};
  }
  const double* option = std::get_if<double>(&press.option);
  if (input != StoryInput::Choice || option == nullptr || *option != std::floor(*option) ||
      *option < 0.0 || *option >= static_cast<double>(options)) {
    return std::nullopt;
  }
  return game::story::DialogueKeys{.clicked = static_cast<std::int64_t>(*option)};
}

contract::CommandId storyCommandOf(StoryKey key) {
  using contract::CommandId;
  switch (key) {
  case StoryKey::Choose:
    return CommandId::StoryChoose;
  case StoryKey::Cancel:
    return CommandId::StoryCancel;
  case StoryKey::Advance:
    break;
  }
  return CommandId::StoryAdvance;
}

StoryWindows storyWindowsOf(const ui::Ui& ui) {
  const ui::UiValue input = ui.setting(StoryInputSetting);
  const std::string* name = std::get_if<std::string>(&input);
  StoryWindows windows{.naming = ui.isScreenOpen(NamingBoxScreen),
                       .dialog = ui.isScreenOpen(DialogScreen)};
  if (name != nullptr && *name == storyInputName(StoryInput::Page)) {
    windows.input = StoryInput::Page;
  } else if (name != nullptr && *name == storyInputName(StoryInput::Choice)) {
    windows.input = StoryInput::Choice;
  }
  return windows;
}

bool storyCommandInWindow(contract::CommandId command, StoryWindows windows) {
  using contract::CommandId;
  switch (command) {
  case CommandId::StoryChoose:
    return windows.input == StoryInput::Choice;
  case CommandId::StoryAdvance:
  case CommandId::StoryCancel:
    return windows.input != StoryInput::None;
  case CommandId::NamingWrite:
  case CommandId::NamingErase:
  case CommandId::NamingAccept:
    return windows.naming;
  case CommandId::DialogAnswer:
    return windows.dialog;
  default:
    return true;
  }
}

} // namespace dwe::app
