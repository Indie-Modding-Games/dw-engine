#pragma once

#include <dwe/assets/digimon_table.hpp>
#include <dwe/game/story/dialogue.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/screens/name_keys.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/story_adapter.hpp>
#include <dwe/ui/ui.hpp>

#include <glm/vec2.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "player_commands.hpp"
#include "story_text_rows.hpp"

namespace dwe::app {

class FieldScene;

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
  void update(const FieldScene& scene, const assets::DigimonTable* species);
  // A screen that says the owner's lines in its own box (the jukebox and the trade menu, whose
  // showMapHeadTextbox writes over the story's box) covers the story's box while it is up, and
  // after it until the story changes the box (the original's box closed with the screen's last
  // line).
  void cover(bool covered);
  // A co-op battle on show puts the box aside; it comes back as it was once the battle is gone.
  void putAside(bool aside);

private:
  void publishView(const FieldScene& scene, const assets::DigimonTable* species);
  [[nodiscard]] std::vector<TextRow> rowsOf(const game::story::DialogueView& view,
                                            const FieldScene& scene,
                                            const assets::DigimonTable* species) const;
  [[nodiscard]] std::string speakerName(const game::story::Speaker& speaker,
                                        const FieldScene& scene,
                                        const assets::DigimonTable* species) const;
  [[nodiscard]] std::int64_t nameColor(const game::story::Speaker& speaker) const;
  [[nodiscard]] std::string tamerName() const;
  [[nodiscard]] std::string partnerName(const screens::NameKeys& names) const;
  [[nodiscard]] std::string pageText(const std::string& key,
                                     const assets::DigimonTable* species) const;
  [[nodiscard]] static std::optional<glm::vec2> originOf(const game::story::DialogueView& view,
                                                         const FieldScene& scene);

  ui::Ui* ui_;
  session::StoryAdapter* story_;
  const session::GameSession* session_;
  std::optional<std::uint32_t> published_;
  bool shown_ = false;
  bool covered_ = false;
  bool aside_ = false;
  // Whether the player holds confirm, as the last press() read it: a story command presses with
  // it, so a confirm held as the box opened still counts only once let go.
  bool confirmHeld_ = false;
  // The view's revision when the cover went: the box stays hidden while the view keeps it.
  std::optional<std::uint32_t> staleRevision_;
};

} // namespace dwe::app
