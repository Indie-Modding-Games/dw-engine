#pragma once

#include <dwe/game/story/dialogue.hpp>
#include <dwe/game/story/story_ports.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/ui/ui.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "flow/options/NamingBox.hpp"
#include "new_game_scene_rules.hpp"

namespace dwe::app {

// What waits for the player: a line to confirm, a selection, the naming box.
enum class InterviewWaiting : std::uint8_t { Nothing, Line, Selection, Naming };

// The answers so far: whose name is asked, the answer that picks the partner (pstat 0xFE) and the
// names given.
struct InterviewNames {
  NameTarget target = NameTarget::Tamer;
  std::optional<std::size_t> answer;
  std::string tamer;
  std::string partner;
};

// The selection that confirms a name (script_menu.c: newGameStateMachine's line 0x1C): its first
// row is the name just given.
inline constexpr std::size_t InterviewNameConfirmLine = 0x1C;
// The last line the opening shows (0x20); the scene's table must reach it.
inline constexpr std::size_t InterviewLastLine = 0x20;

// The new game's text box (script_menu.c: showNewGameDialogue, showNewGameSelection): the scene's
// line or its two choices, shown a row a frame, and the presses that close or pick them.
class InterviewBox {
public:
  InterviewBox(ui::Ui& ui, std::vector<std::string> lines, const NewGameSceneRules& rules,
               game::story::SoundPort* sound);

  // The scene's line in the box, waiting for confirm; or its two choices, the cursor on the
  // first. `now` is the scene's tick: presses count once the page is drawn.
  void say(std::size_t line, const InterviewNames& names, std::uint64_t now);
  void ask(std::size_t line, const InterviewNames& names, std::uint64_t now);
  void close();

  [[nodiscard]] InterviewWaiting waiting() const { return page_.waiting; }
  void wait(InterviewWaiting waiting) { page_.waiting = waiting; }
  // No press counts while the page is still being drawn (script_textbox.c:
  // flipIdleTextboxPage).
  [[nodiscard]] bool takesPresses(std::uint64_t now) const { return now >= page_.inputFrom; }
  // The lines shown so far (story_textbox.page).
  [[nodiscard]] std::uint32_t pages() const { return page_.count; }

  // The shown line: true once confirmed, and the box waits for nothing.
  bool confirmLine(const input::InputState& input, const game::story::DialogueKeys& asked);
  // The shown choices: the row picked once confirmed, and the box waits for nothing.
  std::optional<std::size_t> select(const input::InputState& input,
                                    const game::story::DialogueKeys& asked,
                                    const InterviewNames& names, std::uint64_t now);
  void play(const game::story::DialogueSound& sound) const;
  [[nodiscard]] ui::Ui& ui() const { return *ui_; }

private:
  struct Page {
    std::optional<std::size_t> line;
    InterviewWaiting waiting = InterviewWaiting::Nothing;
    std::size_t cursor = 0;
    std::uint32_t count = 0;
    // The tick the shown page is drawn by; presses before it do not count.
    std::uint64_t inputFrom = 0;
  };

  void show(const InterviewNames& names, std::uint64_t now);
  [[nodiscard]] std::string lineText(std::size_t line, const InterviewNames& names) const;

  ui::Ui* ui_;
  std::vector<std::string> lines_;
  std::uint32_t frameTicks_;
  SceneSounds sounds_;
  game::story::SoundPort* sound_;
  Page page_;
};

} // namespace dwe::app
