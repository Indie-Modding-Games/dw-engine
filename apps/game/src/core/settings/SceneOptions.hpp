#pragma once

#include <OptionId.hpp>
#include <RouteTable.hpp>
#include <dwe/audio/output.hpp>

#include <cstddef>
#include <optional>
#include <string_view>
#include <tuple>
#include <utility>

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
  // The graphics' rows, one per GraphicsOptionIds, before the table that uses them.
  template <std::size_t... At>
  static constexpr auto graphicsRoutes(std::index_sequence<At...> /*rows*/) {
    return routing::commands(routing::on<GraphicsOptionIds.at(At)>(
        &SceneOptions::graphicsOption<GraphicsOptionIds.at(At)>)...);
  }

public:
  static constexpr std::string_view Name = "scene_options";
  static constexpr auto routes() {
    using contract::OptionId;
    using S = SceneOptions;
    return std::tuple_cat(
        graphicsRoutes(std::make_index_sequence<GraphicsOptionIds.size()>{}),
        routing::commands(
            routing::on<OptionId::Reverb>(&S::volumeOption<&VolumeChanger::changeReverb>),
            routing::on<OptionId::MusicVolume>(&S::volumeOption<&VolumeChanger::changeMusic>),
            routing::on<OptionId::EffectsVolume>(&S::volumeOption<&VolumeChanger::changeEffects>),
            routing::on<OptionId::ChibiStyle>(&S::chibiStyle),
            routing::on<OptionId::HdScenery>(&S::changeHdScenery),
            routing::on<OptionId::WalkControl>(&S::walkControlOption),
            routing::on<OptionId::Weather>(&S::weather),
            routing::on<OptionId::Seasons>(&S::seasons)));
  }

  SceneOptions(const OptionContext& context, MouseSteering& mouse, audio::Audio& sound,
               const GraphicsOptions& startGraphics);

  void publish(std::optional<bool> routeWalksWithMouse);

  [[nodiscard]] GraphicsChanger& graphics() { return graphics_; }
  [[nodiscard]] const WalkControlChanger& walkControl() const { return walkControl_; }
  void changeHdScenery(const ui::UiValue& value);

private:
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

  OptionContext context_;
  MouseSteering& mouse_;
  GraphicsChanger graphics_;
  VolumeChanger volumes_;
  HdSceneryChanger hdScenery_;
  WalkControlChanger walkControl_;
  ChibiModeChanger chibiMode_;
};

} // namespace dwe::app
