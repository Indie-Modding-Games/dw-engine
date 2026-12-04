#pragma once

#include <dwe/audio/output.hpp>

#include <optional>
#include <string_view>
#include <vector>

#include "chibi_style.hpp"
#include "core/display/GraphicsOptions.hpp"
#include "core/settings/OptionContext.hpp"
#include "core/settings/VolumeSetting.hpp"
#include "hd_scenery_setting.hpp"
#include "walk_control.hpp"

namespace dwe::app {

class MouseSteering;

// The options of what the game shows and sounds like: the graphics, the volumes, HD scenery, the
// chibi style, the walk's control, the weather and the seasons.
class SceneOptions {
public:
  SceneOptions(const OptionContext& context, MouseSteering& mouse, audio::Audio& sound,
               const GraphicsOptions& startGraphics);

  void publish(std::optional<bool> routeWalksWithMouse);
  bool apply(const ui::UiCommand& command);

  [[nodiscard]] GraphicsChanger& graphics() { return graphics_; }
  [[nodiscard]] const WalkControlChanger& walkControl() const { return walkControl_; }
  void changeHdScenery(const ui::UiValue& value);

private:
  using Handler = void (SceneOptions::*)(const ui::UiValue&);
  struct Route {
    contract::OptionId option;
    Handler handler;
  };

  template <contract::OptionId Option>
  void graphicsOption(const ui::UiValue& value) {
    graphics_.change(Option, value, context_.ui);
  }
  template <void (VolumeChanger::*Change)(const ui::UiValue&, ui::Ui&)>
  void volumeOption(const ui::UiValue& value) {
    (volumes_.*Change)(value, context_.ui);
  }
  void chibiStyle(const ui::UiValue& value);
  void walkControlOption(const ui::UiValue& value);
  void weather(const ui::UiValue& value);
  void seasons(const ui::UiValue& value);
  [[nodiscard]] static const std::vector<Route>& routes();

  OptionContext context_;
  MouseSteering& mouse_;
  GraphicsChanger graphics_;
  VolumeChanger volumes_;
  HdSceneryChanger hdScenery_;
  WalkControlChanger walkControl_;
  ChibiModeChanger chibiMode_;
};

} // namespace dwe::app
