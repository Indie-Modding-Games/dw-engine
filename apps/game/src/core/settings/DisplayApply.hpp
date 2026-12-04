#pragma once

#include <CommandId.hpp>
#include <RouteTable.hpp>
#include <dwe/ui/ui.hpp>

#include <string_view>

#include "commands/SharedCommandTargets.hpp"
#include "core/settings/DisplayOptions.hpp"
#include "core/settings/UserConfig.hpp"
#include "core/ui/UiShell.hpp"
#include "platform/PlatformShell.hpp"

namespace dwe::app {

// The window's and the UI's side of the app: the boot's skin preview, the display's options
// (DisplayOptions, on the option router) and the game's menu once nothing kept it shut
// (MenuButtonOrder::Display).
class DisplayApply final : public MenuButtonTarget {
public:
  static constexpr std::string_view Name = "display";
  static constexpr auto routes() {
    return routing::commands(
        routing::on<contract::CommandId::UiSkinPreview>(&DisplayApply::previewSkin));
  }

  DisplayApply(UserConfig& config, PlatformShell& shell, UiShell& ui);

  // Publishes the display's rows as the run starts.
  void publish() { options_.publish(); }
  [[nodiscard]] DisplayOptions& options() { return options_; }
  // The boot's skin picker shows a skin as its cursor moves, without saving it.
  void previewSkin(const ui::UiValue& skin);
  bool pressMenu() override;

private:
  UiShell& ui_;
  DisplayOptions options_;
};

} // namespace dwe::app
