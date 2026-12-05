#pragma once

#include <DebugTuning.hpp>

#include <vector>

#include "TuningClockTab.hpp"
#include "TuningEditBuffers.hpp"
#include "TuningModel.hpp"

namespace dwe::debug {

// The overlay's tuning window (R3.4): the rulesets and their values, edited live; the game clock;
// and what the systems see, with the tabs they add.
class TuningPanel {
public:
  explicit TuningPanel(const TuningTarget& target) : model_(target) {}

  // Adds a system's tab after the built-in ones.
  void addTab(TuningTab tab) { tabs_.push_back(std::move(tab)); }

  // Builds the window; open turns false when it is closed.
  void draw(bool& open);

private:
  void drawRulesetTab();
  void drawRulesetChooser();
  void drawOutcome();
  void drawReload();
  void drawSection(const TuningSection& section);
  void drawNode(const TuningSection& section, const TuningNode& node);
  void drawValue(const TuningSection& section, const TuningNode& node);
  void drawSystemsTab();
  static void drawCustomTab(const TuningTab& tab);

  TuningModel model_;
  std::vector<TuningTab> tabs_;
  TuningEditBuffers buffers_;
  TuningClockTab clock_;
};

} // namespace dwe::debug
