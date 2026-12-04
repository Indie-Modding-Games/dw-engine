#pragma once

#include <CommandId.hpp>
#include <RouteTable.hpp>
#include <dwe/ui/ui.hpp>

#include <string>
#include <string_view>

#include "commands/SharedCommandTargets.hpp"
#include "core/settings/UserConfig.hpp"
#include "core/ui/UiShell.hpp"
#include "display_settings.hpp"
#include "minimap_setting.hpp"
#include "platform/PlatformShell.hpp"

namespace dwe::app {

// The UI's own commands that change the window, the display or the UI itself (language, font,
// skin, minimap), applied and published back so the menu's pages show the current state. It shows
// the game's menu once nothing kept it shut (MenuButtonOrder::Display).
class DisplayApply final : public MenuButtonTarget {
public:
  static constexpr std::string_view Name = "display";
  static constexpr auto routes() {
    return routing::commands(
        routing::on<contract::CommandId::UiSkinPreview>(&DisplayApply::previewSkin));
  }

  DisplayApply(UserConfig& config, PlatformShell& shell, UiShell& ui);

  // Publishes the display's rows as the run starts.
  void publish();
  // Applies a command no other part took.
  void apply(const ui::UiCommand& command);
  // The boot's skin picker shows a skin as its cursor moves, without saving it.
  void previewSkin(const ui::UiValue& skin);
  bool pressMenu() override;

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
