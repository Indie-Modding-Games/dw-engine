#pragma once

#include <dwe/ui/ui.hpp>

#include <string>

#include "core/settings/UserConfig.hpp"
#include "core/ui/UiShell.hpp"
#include "display_settings.hpp"
#include "minimap_setting.hpp"
#include "platform/PlatformShell.hpp"

namespace dwe::app {

// The UI's own commands that change the window, the display or the UI itself (language, font,
// skin, minimap), applied and published back so the menu's pages show the current state.
class DisplayApply {
public:
  DisplayApply(UserConfig& config, PlatformShell& shell, UiShell& ui);

  // Publishes the display's rows as the run starts.
  void publish();
  // Applies a command no other part took. Returns false for quit.
  [[nodiscard]] bool apply(const ui::UiCommand& command);

private:
  void fullscreen(bool on);
  void uiScale(double scale);
  void vsync(bool on);

  PlatformShell& shell_;
  UiShell& ui_;
  UserConfig& config_;
  DisplayChanger display_;
  MinimapChanger minimap_;
};

} // namespace dwe::app
