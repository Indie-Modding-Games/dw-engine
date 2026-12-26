#pragma once

#include <InputState.hpp>
#include <PlatformEvents.hpp>
#include <PlatformWindow.hpp>
#include <Ui.hpp>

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
  platform::SafeInsets safeInsets;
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
