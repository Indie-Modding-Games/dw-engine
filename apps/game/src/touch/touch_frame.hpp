#pragma once

#include <dwe/input/input_state.hpp>
#include <dwe/platform/events.hpp>
#include <dwe/platform/window.hpp>
#include <dwe/ui/ui.hpp>

#include <vector>

namespace dwe::routing {
class CommandRouter;
} // namespace dwe::routing

namespace dwe::app {
class DsPanel;
class PlaySession;
} // namespace dwe::app

namespace dwe::app::touch {

// What the touch HUD reads before the platform's events of a frame.
struct TouchFrameStart {
  const DsPanel& ds;
  platform::PixelSize window;
  double nowSeconds = 0.0;
  std::vector<platform::Event>& events;
};

// What the touch HUD reads and feeds after the platform's events of a frame.
struct TouchFrame {
  std::vector<platform::Event>& events;
  const input::InputState& input;
  ui::Ui& ui;
  // The fan's commands go through the game's routes while a game plays.
  routing::CommandRouter& router;
  PlaySession* play = nullptr;
};

} // namespace dwe::app::touch
