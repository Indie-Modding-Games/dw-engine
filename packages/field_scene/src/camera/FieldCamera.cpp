#include "camera/FieldCamera.hpp"

#include <FieldFeature.hpp>
#include <FieldParts.hpp>
#include <MapCamera.hpp>
#include <Ui.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <optional>
#include <utility>

#include "scene/FieldCore.hpp"

namespace dwe::app {

namespace {

const FramingRules Framing{};

} // namespace

glm::vec2 FieldCamera::frameShift(const render::MapCamera& camera, glm::vec2 player,
                                  std::optional<FramedPartner> partner, double seconds) {
  std::optional<glm::vec2> target;
  if (partner && partner->height > Framing.liftFrom) {
    const std::optional<render::BackgroundPoint> feet = camera.projectToBackground(partner->feet);
    const std::optional<render::BackgroundPoint> top =
        camera.projectToBackground(partner->feet + glm::vec3{0.0F, partner->height, 0.0F});
    if (feet && top) {
      const std::array<glm::vec2, 2> points{feet->pixel, top->pixel};
      target = framingTarget(player, points, Framing);
    }
  }
  return state_.framing.settle(target, seconds, Framing);
}

void publishPlayerPoint(ui::UiFrame& ui, const FieldFeature& scene) {
  // The bone is about the player's waist; a lift of 120 units over the feet (an estimate, not
  // measured).
  constexpr float WaistLift = 120.0F;
  constexpr double WindowPercent = 100.0;
  glm::vec3 point = scene.field().actors().host().state().position;
  point.y += WaistLift;
  const std::optional<glm::vec2> fraction = scene.parts().view.camera.worldToWindowFraction(point);
  ui.setSetting("field.player_x", fraction ? fraction->x * WindowPercent : 50.0);
  ui.setSetting("field.player_y", fraction ? fraction->y * WindowPercent : 50.0);
}

const render::MapCamera* FieldCamera::camera() const {
  return core_.mapRenderer->hasMap() ? &core_.mapRenderer->camera() : nullptr;
}

std::optional<glm::vec3> FieldCamera::pickGround(glm::vec2 windowPixel) const {
  if (!core_.mapRenderer->hasMap()) {
    return std::nullopt;
  }
  const float scale = core_.graphics.renderScale < 100
                          ? static_cast<float>(core_.graphics.renderScale) / 100.0F
                          : 1.0F;
  return core_.mapRenderer->camera().pickGround(windowPixel * scale);
}

std::optional<glm::vec2> FieldCamera::worldToWindow(glm::vec3 world) const {
  if (!core_.mapRenderer->hasMap()) {
    return std::nullopt;
  }
  return core_.mapRenderer->camera().worldToWindow(world);
}

std::optional<glm::vec2> FieldCamera::worldToWindowFraction(glm::vec3 world) const {
  const std::optional<glm::vec2> pixel = worldToWindow(world);
  if (!pixel) {
    return std::nullopt;
  }
  return *pixel / core_.mapRenderer->camera().viewportSize();
}

bool FieldCamera::boxOnScreen(glm::vec3 feet, float radius, float height) const {
  constexpr std::array<std::pair<float, float>, 4> Quadrants{
      {{1.0F, 1.0F}, {1.0F, -1.0F}, {-1.0F, 1.0F}, {-1.0F, -1.0F}}};
  for (const float up : {0.0F, height}) {
    for (const auto& [sideX, sideZ] : Quadrants) {
      const std::optional<glm::vec2> fraction = worldToWindowFraction(
          {feet.x + (radius * sideX), feet.y + up, feet.z + (radius * sideZ)});
      if (fraction && fraction->x >= 0.0F && fraction->x <= 1.0F && fraction->y >= 0.0F &&
          fraction->y <= 1.0F) {
        return true;
      }
    }
  }
  return false;
}

std::optional<glm::vec2> FieldCamera::followPixel(glm::vec3 player, bool following) {
  return followPixel(player, following, std::nullopt, 0.0);
}

std::optional<glm::vec2> FieldCamera::followPixel(glm::vec3 player, bool following,
                                                  std::optional<FramedPartner> partner,
                                                  double seconds) {
  if (!core_.mapRenderer->hasMap()) {
    return std::nullopt;
  }
  const render::MapCamera& camera = core_.mapRenderer->view().mapCamera();
  const std::optional<render::BackgroundPoint> playerPoint = camera.projectToBackground(player);
  if (!playerPoint) {
    return std::nullopt;
  }
  std::optional<glm::vec2> script;
  if (const std::optional<glm::vec3> scripted = core_.field->stage().camera().scripted()) {
    const std::optional<render::BackgroundPoint> point = camera.projectToBackground(*scripted);
    if (!point) {
      return std::nullopt;
    }
    script = point->pixel;
  }
  glm::vec2 focus = state_.cameraFollow.update(playerPoint->pixel, following, script);
  if (state_.frameTallPartner && !script) {
    focus += frameShift(camera, playerPoint->pixel, partner, following ? seconds : 0.0);
  } else {
    state_.framing.reset();
  }
  // The point under the focus on the player's ground, where a script's camera starts.
  core_.field->stage().camera().setRest(
      camera.pickGround(camera.backgroundToWindow(focus), player.y));
  return focus;
}

} // namespace dwe::app
