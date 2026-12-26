#include "core/settings/MapLayersOptions.hpp"

#include <variant>

namespace dwe::app {

render::MapLayersLook mapLayersLook(const MapSettings& settings) {
  return {.living = settings.livingMaps.value_or(true),
          .cameraDepth = settings.cameraDepth.value_or(true),
          .flow = settings.livingMaps.has_value() || settings.flowDefault};
}

void MapLayersOptions::publish() {
  const render::MapLayersLook look = mapLayersLook(context_.config.settings.maps);
  context_.ui.setSetting(LivingMapsSetting, look.living);
  context_.ui.setSetting(CameraDepthSetting, look.cameraDepth);
}

void MapLayersOptions::changeLiving(const ui::UiValue& value) {
  keep(context_.config.settings.maps.livingMaps, value);
}

void MapLayersOptions::changeCameraDepth(const ui::UiValue& value) {
  keep(context_.config.settings.maps.cameraDepth, value);
}

void MapLayersOptions::keep(std::optional<bool>& saved, const ui::UiValue& value) {
  if (const bool* on = std::get_if<bool>(&value)) {
    saved = *on;
    context_.keep([this](PlaySession& play) {
      play.scene().parts().look.graphics.setMapLayers(mapLayersLook(context_.config.settings.maps));
    });
  }
  publish();
}

} // namespace dwe::app
