#pragma once

#include <MapLayersLook.hpp>
#include <OptionId.hpp>
#include <RouteTable.hpp>

#include <optional>
#include <string_view>

#include "core/settings/OptionContext.hpp"

namespace dwe::app {

// The options of the maps drawn in layers (apps/docs/formats/map-layers.md): their pieces, lamps
// and water move, and their planes slide apart as the camera moves. They change only the look.
inline constexpr std::string_view LivingMapsSetting = "living_maps";
inline constexpr std::string_view CameraDepthSetting = "camera_depth";

// The look the saved choices give: all of it when nothing is chosen.
[[nodiscard]] render::MapLayersLook mapLayersLook(const MapSettings& settings);

class MapLayersOptions {
public:
  static constexpr std::string_view Name = "map_layers_options";
  static constexpr auto routes() {
    using contract::OptionId;
    return routing::commands(
        routing::on<OptionId::LivingMaps>(&MapLayersOptions::changeLiving),
        routing::on<OptionId::CameraDepth>(&MapLayersOptions::changeCameraDepth));
  }

  explicit MapLayersOptions(const OptionContext& context) : context_{context} {}

  void publish();
  // Keep, save and show the choice; anything but a boolean changes nothing.
  void changeLiving(const ui::UiValue& value);
  void changeCameraDepth(const ui::UiValue& value);

private:
  void keep(std::optional<bool>& saved, const ui::UiValue& value);

  OptionContext context_;
};

} // namespace dwe::app
