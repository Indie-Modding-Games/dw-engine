#pragma once

#include "core/settings/UserConfig.hpp"

namespace dwe::ui {
class Ui;
} // namespace dwe::ui

namespace dwe::app {

// Tells a player who already played, once per settings file, that the game has two styles
// (StyleOptions.hpp): over the first screen that no movie or other start notice covers.
class StyleNotice {
public:
  StyleNotice(UserConfig& config, ui::Ui& ui) : config_{config}, ui_{ui} {}

  void tick(double frameSeconds, bool covered);

private:
  UserConfig& config_;
  ui::Ui& ui_;
  double left_ = 0.0;
};

} // namespace dwe::app
