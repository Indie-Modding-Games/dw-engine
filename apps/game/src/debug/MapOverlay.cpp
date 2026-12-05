#include "debug/MapOverlay.hpp"

#include <CoreLog.hpp>

#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"
#include "map_debug_overlay.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {

void MapOverlay::bind(script::ScriptVm& scripts) {
  scripts.bindCommand(MapOverlayCommand, [this](std::string_view value) {
    show(value == "on"    ? std::optional<bool>{true}
         : value == "off" ? std::optional<bool>{false}
                          : std::nullopt);
  });
}

bool MapOverlay::show(std::optional<bool> on) {
  shown_ = on.value_or(!shown_);
  core::logInfo("game: map overlay {}", shown_ ? "on" : "off");
  return shown_;
}

void MapOverlay::draw(const PlaySession* play, bool showingMovie, debug::DebugUi& debugUi) {
  shapes_.clear();
  if (shown_ && !showingMovie && play != nullptr && play->scene().parts().view.camera.camera()) {
    const FieldFeature& scene = play->scene();
    buildMapOverlay(
        scene.queries().map(), scene.field().terrain().collision(), scene.field().rules().triggers,
        [&scene](glm::vec3 world) {
          return scene.parts().view.camera.worldToWindowFraction(world);
        },
        shapes_);
  }
  debugUi.setShapes(shapes_);
}

} // namespace dwe::app
