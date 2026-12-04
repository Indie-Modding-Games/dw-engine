#pragma once

#include <ArgumentConversion.hpp>
#include <OptionId.hpp>
#include <RouteTable.hpp>
#include <dwe/platform/window.hpp>
#include <dwe/ui/ui.hpp>

#include <string>
#include <string_view>

#include "UiDemoState.hpp"

namespace dwe::app {

// The pause menu's options the demo applies (the minimap's, fullscreen, the UI scale, vsync) and
// publishes back. Lives as long as the option router it adds its routes to.
class DemoOptionRoutes {
public:
  static constexpr std::string_view Name = "ui_demo_options";
  static constexpr auto routes() {
    using contract::OptionId;
    using routing::as;
    using routing::on;
    using routing::ValueOf;
    using S = DemoOptionRoutes;
    return routing::commands(
        on<OptionId::Minimap>(&S::minimap), on<OptionId::MinimapVisible>(&S::minimap),
        on<OptionId::MinimapSize>(&S::minimapSize, as<ValueOf<std::string>>),
        on<OptionId::Fullscreen>(&S::fullscreen, as<ValueOf<bool>>),
        on<OptionId::UiScale>(&S::uiScale, as<ValueOf<double>>), on<OptionId::Vsync>(&S::vsync));
  }

  DemoOptionRoutes(ui::Ui& ui, platform::Window& window, DemoDisplaySettings& settings)
      : ui_{ui}, window_{window}, settings_{settings} {}

private:
  void minimap(const ui::UiValue& value);
  void minimapSize(const std::string& size);
  void fullscreen(bool on);
  void uiScale(double scale);
  void vsync();

  ui::Ui& ui_;
  platform::Window& window_;
  DemoDisplaySettings& settings_;
};

} // namespace dwe::app
