#pragma once

#include <dwe/ui/ui.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <utility>

#include "new_game_randomizer.hpp"

namespace dwe::app {

// The new game's randomizer screen (ui/new_game_randomizer) over the title: shown for a mode that
// offers it, hidden once the player starts or goes back.
class RandomizerStep {
public:
  explicit RandomizerStep(ui::Ui& ui) : ui_(&ui) {}

  // The system clipboard, for the randomizer's seed.
  void setClipboard(std::function<std::string()> clipboard) {
    randomizer_.setClipboard(std::move(clipboard));
  }
  // Starts over with this seed and shows the screen.
  void open(std::uint64_t seed);
  // One of the screen's actions; the screen hides on Start and Back.
  NewGameRandomizer::Outcome act(std::string_view action);
  [[nodiscard]] bool shown() const { return shown_; }
  [[nodiscard]] const game::randomizer::RunSettings& run() const { return randomizer_.run(); }
  // Whether the seed field takes the keyboard's letters, and the letters typed.
  [[nodiscard]] bool takesText() const { return shown_ && randomizer_.takesText(); }
  void type(std::string_view text, bool enter);
  // The screen was hidden with the whole title.
  void forget() { shown_ = false; }

private:
  void publish();

  ui::Ui* ui_;
  NewGameRandomizer randomizer_;
  bool shown_ = false;
};

} // namespace dwe::app
