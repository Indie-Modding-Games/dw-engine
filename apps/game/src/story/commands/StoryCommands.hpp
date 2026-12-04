#pragma once

#include <CommandId.hpp>
#include <dwe/game/story/dialogue.hpp>
#include <dwe/ui/ui.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::app {

// The UI API's story, naming and dialog commands (apps/docs/modding/ui-api.md, namespaces story,
// naming and dialog; CommandId::StoryAdvance and the rest): what a UI may ask of the story's boxes
// while they wait for the player, the same presses the player's buttons give. The game takes the
// player's buttons itself; these let a UI that draws the boxes its own way (an addon, the pointer)
// answer them too.

// A press a UI asks of the story's boxes (story.advance, story.choose, story.cancel): confirm, as
// the confirm button (a page goes on, a selection takes its cursor); an option of a selection, from
// 0, as a click on it; cancel, as the cancel button.
enum class StoryKey : std::uint8_t { Advance, Choose, Cancel };

struct StoryPress {
  StoryKey key = StoryKey::Advance;
  // The option story.choose picks.
  ui::UiValue option;
};

// What the story's textboxes wait for from the player, as the UI reads it
// (story_textbox.input): "page", "choice" or "" for nothing.
inline constexpr std::string_view StoryInputSetting = "story_textbox.input";
// How many pages the textboxes have shown (story_textbox.page): one more with each page.
inline constexpr std::string_view StoryPageSetting = "story_textbox.page";

enum class StoryInput : std::uint8_t { None, Page, Choice };

[[nodiscard]] std::string_view storyInputName(StoryInput input);
[[nodiscard]] StoryInput storyInputOf(game::story::DialogueInput input);

// The presses a story press gives the textboxes that wait for `input` with `options` options;
// nullopt when the boxes take no such press now (a choice outside a selection, an option it lacks,
// anything while they wait for nothing).
[[nodiscard]] std::optional<game::story::DialogueKeys>
storyKeysOf(const StoryPress& press, StoryInput input, std::int64_t options);
// The command that asks for the press.
[[nodiscard]] contract::CommandId storyCommandOf(StoryKey key);

// What a naming command asks of the naming box (naming.write(text) writes the letters of the grid
// in text, as the keyboard's typing; naming.erase() takes the last letter back, as cancel;
// naming.accept() is OK, which takes a name that is not empty).
struct NamingAsk {
  std::string text;
  bool erase = false;
  bool accept = false;
};

// The windows in which the game takes the story's, the naming box's and the dialog's commands from
// a UI addon, as the game's own boxes take the player's buttons: the textboxes waiting for a page
// or a choice, the naming box open, the dialog open.
struct StoryWindows {
  StoryInput input = StoryInput::None;
  bool naming = false;
  bool dialog = false;
};

[[nodiscard]] StoryWindows storyWindowsOf(const ui::Ui& ui);

// Whether a command of the story, the naming box or the dialog comes in its window; any other
// command is not theirs to refuse.
[[nodiscard]] bool storyCommandInWindow(contract::CommandId command, StoryWindows windows);

} // namespace dwe::app
