#pragma once

#include <dwe/assets/digimon_table.hpp>
#include <dwe/game/story/dialogue.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/story_adapter.hpp>
#include <dwe/ui/ui.hpp>

#include <cstdint>
#include <optional>

#include "player_commands.hpp"
#include "story/text/StoryPageText.hpp"

namespace dwe::app {

class FieldFeature;

// The story's textboxes on screen: it publishes the dialogue's view (packages/game/story: Dialogue)
// to the story_textbox document, its pages split in rows of coloured runs, and feeds the dialogue
// the player's keys.
class StoryTextbox {
public:
  StoryTextbox(ui::Ui& ui, session::StoryAdapter& story, const session::GameSession& session);
  ~StoryTextbox();
  StoryTextbox(const StoryTextbox&) = delete;
  StoryTextbox& operator=(const StoryTextbox&) = delete;
  StoryTextbox(StoryTextbox&&) = delete;
  StoryTextbox& operator=(StoryTextbox&&) = delete;

  // Once per engine tick while the field runs and no menu takes the keys.
  void press(const StoryButtons& buttons, const input::InputState& pointerInput);
  // The UI API's story commands (story/commands/StoryCommands.hpp): the presses they give reach the
  // dialogue only while the box on show waits for them, as the player's would. True for a story
  // command, taken or not.
  bool handle(const ui::UiCommand& command);
  // Once per frame: publishes the view when it changed, and what the box waits for.
  void update(const FieldFeature& scene, const assets::DigimonTable* species);
  // A screen that says the owner's lines in its own box (the jukebox and the trade menu, whose
  // showMapHeadTextbox writes over the story's box) covers the story's box while it is up, and
  // after it until the story changes the box (the original's box closed with the screen's last
  // line).
  void cover(bool covered);
  // A co-op battle on show puts the box aside; it comes back as it was once the battle is gone.
  void putAside(bool aside);

private:
  // Whether the box is on show, and what keeps it hidden.
  struct Display {
    std::optional<std::uint32_t> published;
    bool shown = false;
    bool covered = false;
    bool aside = false;
    // The view's revision when the cover went: the box stays hidden while the view keeps it.
    std::optional<std::uint32_t> staleRevision;
  };

  void publishView(const FieldFeature& scene, const assets::DigimonTable* species);

  ui::Ui* ui_;
  session::StoryAdapter* story_;
  StoryPageText text_;
  Display display_;
  // Whether the player holds confirm, as the last press() read it: a story command presses with
  // it, so a confirm held as the box opened still counts only once let go.
  bool confirmHeld_ = false;
};

} // namespace dwe::app
