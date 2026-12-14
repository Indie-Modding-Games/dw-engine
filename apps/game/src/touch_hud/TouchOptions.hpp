#pragma once

#include <OptionId.hpp>
#include <RouteTable.hpp>
#include <Ui.hpp>

#include <string_view>

#include "core/settings/UserConfig.hpp"
#include "touch_hud/icons/TouchHud.hpp"

namespace dwe::app {

inline constexpr std::string_view TouchScaleSetting = "touch_scale";
inline constexpr std::string_view TouchOpacitySetting = "touch_opacity";
inline constexpr std::string_view RefreshRateSetting = "refresh_rate";
// Whether the run has touch buttons / a screen whose refresh rate it can ask for; the options page
// lists their rows only then.
inline constexpr std::string_view TouchAvailableSetting = "touch.available";
inline constexpr std::string_view RefreshRateAvailableSetting = "refresh_rate.available";

// The size and opacity of the touch buttons and the refresh rate asked of the screen: applied at
// once, published back and saved with the user's settings (launcher choices keep their ranges).
class TouchOptions {
public:
  struct Deps {
    ui::Ui& ui;
    touch::TouchHud& hud;
    UserConfig& config;
  };

  static constexpr std::string_view Name = "touch_options";
  static constexpr auto routes() {
    using contract::OptionId;
    using routing::as;
    using routing::on;
    using routing::ValueOf;
    using S = TouchOptions;
    return routing::commands(on<OptionId::TouchScale>(&S::scale, as<ValueOf<double>>),
                             on<OptionId::TouchOpacity>(&S::opacity, as<ValueOf<double>>),
                             on<OptionId::RefreshRate>(&S::refreshRate, as<ValueOf<double>>));
  }

  explicit TouchOptions(const Deps& deps) : deps_{deps} {}

  // Publishes the three values and whether their rows apply, as the run starts.
  void publish();

  void scale(double percent);
  void opacity(double percent);
  void refreshRate(double hertz);

private:
  void applySizing();

  Deps deps_;
};

} // namespace dwe::app
