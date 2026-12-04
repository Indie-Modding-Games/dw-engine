#pragma once

#include <ArgumentConversion.hpp>
#include <OptionId.hpp>
#include <RouteTable.hpp>
#include <dwe/ui/ui.hpp>

#include <string>
#include <string_view>

#include "core/settings/UserConfig.hpp"
#include "core/ui/UiShell.hpp"
#include "display_settings.hpp"
#include "minimap_setting.hpp"
#include "platform/PlatformShell.hpp"

namespace dwe::app {

// The options that change the window, the display or the UI itself (language, font, skin,
// minimap), applied and published back so the menu's pages show the current state. A value of the
// wrong kind is invalid: the dispatch logs it as unhandled.
class DisplayOptions {
public:
  static constexpr std::string_view Name = "display_options";
  static constexpr auto routes() {
    using contract::OptionId;
    using routing::as;
    using routing::on;
    using routing::ValueOf;
    using S = DisplayOptions;
    return routing::commands(on<OptionId::Language>(&S::language, as<ValueOf<std::string>>),
                             on<OptionId::Minimap>(&S::minimap),
                             on<OptionId::MinimapVisible>(&S::minimap),
                             on<OptionId::MinimapSize>(&S::minimapSize),
                             on<OptionId::Fullscreen>(&S::fullscreen, as<ValueOf<bool>>),
                             on<OptionId::UiScale>(&S::uiScale, as<ValueOf<double>>),
                             on<OptionId::TextFont>(&S::textFont, as<ValueOf<std::string>>),
                             on<OptionId::UiSkin>(&S::uiSkin, as<ValueOf<std::string>>),
                             on<OptionId::Vsync>(&S::vsync, as<ValueOf<bool>>));
  }

  DisplayOptions(UserConfig& config, PlatformShell& shell, UiShell& ui);

  // Publishes the display's rows as the run starts.
  void publish();

private:
  void language(const std::string& language);
  // minimap, and minimap_visible from older settings.
  void minimap(const ui::UiValue& value);
  void minimapSize(const ui::UiValue& value);
  void fullscreen(bool on);
  void uiScale(double scale);
  void textFont(const std::string& font);
  void uiSkin(const std::string& skin);
  void vsync(bool on);

  PlatformShell& shell_;
  UiShell& ui_;
  UserConfig& config_;
  DisplayChanger display_;
  MinimapChanger minimap_;
};

} // namespace dwe::app
