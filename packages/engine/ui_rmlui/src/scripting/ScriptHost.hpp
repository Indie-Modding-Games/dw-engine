#pragma once

#include <UiCommand.hpp>
#include <UiHostText.hpp>
#include <UiPromptGlyph.hpp>
#include <UiValue.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::ui {

// What a command a document sends came to.
enum class SendResult : std::uint8_t { Sent, Full, Refused };

// What the Lua API asks of the UI.
struct ScriptHost {
  // Queues a command for the app (true: an addon's document sends it): full when the queue is, or
  // refused by the host the backend runs behind.
  std::function<SendResult(UiCommand, bool)> send;
  // Whether an addon's document may send a command (Ui::setAddonCommandFilter).
  std::function<bool(std::string_view)> addonCommand;
  // Keeps the latest value a document reports for the game to read when it draws; false when the
  // documents report too many names.
  std::function<bool(UiCommand)> report;
  std::function<UiValue(std::string_view)> setting;
  std::function<std::string(std::string_view)> prompt;
  // The glyph of the control that triggers an action on the device in use (prompts.hpp).
  std::function<PromptGlyph(std::string_view)> glyph;
  // The player's texts and the languages they can choose.
  const HostText* texts = nullptr;
  // The skins the player can choose, by id, and the text key of a skin's name (empty for an unknown
  // id).
  std::function<std::vector<std::string>()> skins;
  std::function<std::string(std::string_view)> skinNameKey;
  // A layout option the skin sets on a screen (ui.layout), nullopt when it sets none.
  std::function<std::optional<std::string>(std::string_view, std::string_view)> layout;
  std::function<std::string()> device;
  std::function<std::string()> gamepadFamily;
  std::function<double()> framesDrawn;
  // Shows a document; a modal one takes the navigation, as the menu document does when the game
  // opens it.
  std::function<void(std::string_view, bool, const UiArguments&)> show;
  // A sound a script plays (ui.cue): a box's "box_open" or "box_close", or "confirm" for a press
  // the navigation does not see; false for any other name.
  std::function<bool(std::string_view)> cue;
  std::function<void(std::string_view)> hide;
  std::function<bool(std::string_view)> isVisible;
};

} // namespace dwe::ui
