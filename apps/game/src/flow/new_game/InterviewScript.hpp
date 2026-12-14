#pragma once

#include <GameSession.hpp>
#include <InputState.hpp>
#include <StoryDialogue.hpp>
#include <StoryPorts.hpp>
#include <Ui.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "flow/new_game/InterviewBox.hpp"
#include "flow/options/NamingBox.hpp"
#include "new_game_scene_rules.hpp"
#include "story/commands/StoryCommands.hpp"

namespace dwe::app {

// Where the questions are: the scene's tick, the state and the state after the shown line, and the
// tick the questions ended on.
struct InterviewProgress {
  std::uint64_t ticks = 0;
  // The questions start once the host turned to the player (pstat 0xF3 = 0).
  bool turned = false;
  std::uint8_t state = 0;
  std::uint8_t next = 0;
  std::optional<std::uint64_t> endTick;
  // A pack's interview: its question, whether its intro was said, the rows picked and the partner.
  std::size_t question = 0;
  bool introSaid = false;
  std::vector<std::size_t> picks;
  std::optional<std::string> partner;
};

// The opening's questions (shop/script_menu.c: newGameStateMachine): each state shows a line or
// the two choices and waits, or acts; the answers pick the partner and the naming box asks the
// names. Then the screen fades out (main.c: newGameScene).
class InterviewScript {
public:
  InterviewScript(ui::Ui& ui, NewGameSceneRules rules, std::vector<std::string> lines,
                  game::story::SoundPort* sound);

  // One engine tick of the scene's clock; true on the tick the host turns to the player and the
  // questions start (pstat 0xF3 = 0).
  bool advance();
  // The player's buttons in this tick, then the state machine.
  void run(const input::InputState& input);
  // A story press of the UI API (story/commands/StoryCommands.hpp): the next tick takes it with the
  // player's buttons, only while the box waits for it. The naming box takes its own asks.
  bool press(const StoryPress& press);
  // What the box waits for now and the pages shown, for the UI (story_textbox.input and .page).
  void publish() const;
  [[nodiscard]] NamingBox& naming() { return naming_; }
  [[nodiscard]] const NamingBox& naming() const { return naming_; }
  [[nodiscard]] float fadeLevel() const;
  [[nodiscard]] bool finished() const;
  [[nodiscard]] session::NewGameChoice choice() const;
  // Closes the naming box and the text box.
  void close();

private:
  void step();
  // The states that do something else than show a line.
  void act();
  void take(const input::InputState& input);

  NewGameSceneRules rules_;
  InterviewBox box_;
  NamingBox naming_;
  InterviewProgress progress_;
  // The presses the UI's story commands gave since the last tick.
  game::story::DialogueKeys asked_;
  InterviewNames names_;
};

} // namespace dwe::app
