#include "CurlingStage.hpp"

#include <CoreMath.hpp>
#include <MapCamera.hpp>
#include <MapDocument.hpp>

#include <cmath>
#include <cstddef>
#include <optional>
#include <span>

#include "CurlingStones.hpp"
#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"

namespace dwe::app {

namespace {

using game::curling::CurlingEvent;

// The characters of the match's Animation events and facings.
constexpr std::int32_t ThrowerPlayer = 0;
constexpr std::int32_t ThrowerOpponent = 1;
constexpr std::int32_t ThrowerPartner = 2;

std::optional<scene::Entity> characterOf(const FieldFeature& scene, std::int32_t who) {
  const game::field::Field& field = scene.field();
  switch (who) {
  case ThrowerPlayer:
    return field.actors().host().entity();
  case ThrowerOpponent:
    return field.npcs().roster().entityOf(CurlingOpponentScriptId);
  case ThrowerPartner:
    return field.actors().partner().entity();
  default:
    return std::nullopt;
  }
}

std::optional<game::curling::Point> rinkPoint(std::optional<glm::vec3> point) {
  if (!point) {
    return std::nullopt;
  }
  const glm::vec3 original = core::fromOriginalAxes(*point);
  return game::curling::Point{.x = static_cast<std::int32_t>(std::lround(original.x)),
                              .z = static_cast<std::int32_t>(std::lround(original.z))};
}

// tickCameraMoveTo: the map's camera to the point, at once here.
void moveCamera(FieldFeature& scene, std::int32_t x, std::int32_t z) {
  game::field::Field& field = scene.field();
  const glm::vec3 ground = field.actors().host().state().position;
  const glm::vec3 to = curlingWorldPoint(x, z, ground.y);
  field.stage().camera().shift(to - field.stage().camera().scripted().value_or(ground));
}

} // namespace

void CurlingStage::begin(FieldFeature& scene) {
  shownRings_ = UnknownRings;
  showCurlingStones(scene, curling_->match());
  showRings(scene, 0);
}

void CurlingStage::apply(FieldFeature& scene, const CurlingEvent& event) {
  switch (event.kind) {
  case CurlingEvent::Kind::Camera:
    moveCamera(scene, event.a, event.b);
    break;
  case CurlingEvent::Kind::Scroll:
    scroll(scene, event.a, event.b);
    break;
  case CurlingEvent::Kind::Follow:
    // moveCameraByDiff: the held camera moves with the thrown stone, without the scroll's clamp.
    scene.field().stage().camera().shift(core::fromOriginalAxes(
        glm::vec3{static_cast<float>(event.a), 0.0F, static_cast<float>(event.b)}));
    break;
  case CurlingEvent::Kind::Animation:
    animate(scene, event.a, event.b);
    break;
  default:
    break;
  }
}

void CurlingStage::placeHands(FieldFeature& scene) {
  const game::curling::Match* match = curling_->match();
  if (match == nullptr) {
    return;
  }
  const game::field::Field& field = scene.field();
  const auto player = rinkPoint(scene.parts().actors.actorPoses.entityNodePoint(
      field.actors().host().entity(), CurlingPlayerHandNode));
  // The first opponent holds its stone beside it on the ground (Match::placeHeldStone).
  std::optional<game::curling::Point> opponent;
  const auto rival = field.npcs().roster().entityOf(CurlingOpponentScriptId);
  if (rival && match->opponent() == game::curling::Opponent::MetalMamemon) {
    opponent = rinkPoint(
        scene.parts().actors.actorPoses.entityNodePoint(*rival, CurlingSecondOpponentHandNode));
  }
  curling_->setHands(player.value_or(game::curling::PlayerMark),
                     opponent.value_or(game::curling::OpponentMark));
}

void CurlingStage::faceCharacters(FieldFeature& scene) const {
  const game::curling::Match* match = curling_->match();
  if (match == nullptr) {
    return;
  }
  for (const std::int32_t who : {ThrowerPlayer, ThrowerOpponent, ThrowerPartner}) {
    const std::optional<std::int32_t> facing = match->facing(static_cast<std::size_t>(who));
    if (const std::optional<scene::Entity> entity = characterOf(scene, who); entity && facing) {
      scene.parts().actors.actorPoses.setEntityYaw(*entity, assets::yawFromOriginal(*facing));
    }
  }
}

void CurlingStage::show(FieldFeature& scene) {
  const game::curling::Match* match = curling_->match();
  showCurlingStones(scene, match);
  if (match != nullptr) {
    showRings(scene, match->litRings());
  }
}

void CurlingStage::end(FieldFeature& scene) {
  showRings(scene, 0);
  clearCurlingStones(scene);
}

void CurlingStage::scroll(FieldFeature& scene, std::int32_t dx, std::int32_t dy) {
  // moveCameraByOffset: the view moves by background pixels and stays inside the background
  // (cameraIsAtEdge keeps cameraX in [0, width - 320]); the held camera moves to the ground point
  // that ends up in the centre.
  game::field::Field& field = scene.field();
  const render::MapCamera& camera = scene.parts().view.camera.mapCamera();
  const glm::vec3 focus =
      field.stage().camera().scripted().value_or(field.actors().host().state().position);
  const std::optional<render::BackgroundPoint> at = camera.projectToBackground(focus);
  if (!at) {
    return;
  }
  const glm::vec2 half = render::OriginalScreenSize * 0.5F;
  const glm::vec2 far = glm::max(half, camera.desc().backgroundSize - half);
  const glm::vec2 pixel =
      glm::clamp(at->pixel + glm::vec2{static_cast<float>(dx), static_cast<float>(dy)}, half, far);
  if (const auto ground = camera.pickGround(camera.backgroundToWindow(pixel), focus.y)) {
    field.stage().camera().shift(*ground - focus);
  }
}

void CurlingStage::showRings(FieldFeature& scene, std::uint32_t lit) {
  // KAR_updateRingMarkers: setMapObjectsFlag shows a lit ring's objects and hides the others.
  if (lit == shownRings_) {
    return;
  }
  const std::span<const game::curling::Ring> rings = curling_->rings();
  for (std::size_t ring = 0; ring < rings.size(); ++ring) {
    const bool shown = ((lit >> ring) & 1U) != 0;
    for (const std::int32_t object : rings[ring].objects) {
      scene.parts().maps.mapObjectModels.setMapObjectFlag(
          object, shown ? 0 : assets::MapObjectInstance::HiddenFlag);
    }
  }
  shownRings_ = lit;
}

void CurlingStage::animate(FieldFeature& scene, std::int32_t who, std::int32_t animation) {
  // startAnimation on the throwers and the partner, held by the routine's script as the story's
  // clips are: the player and the partner until the script lets go, the opponent until its
  // animation goes back to 0 (StoryStage::animate).
  const std::optional<scene::Entity> entity = characterOf(scene, who);
  if (!entity || animation < 0) {
    return;
  }
  game::field::Field& field = scene.field();
  if (who == ThrowerOpponent) {
    field.npcs().scripts().setScriptedAnimation(CurlingOpponentScriptId, animation);
    if (animation == 0) {
      field.stage().script().releaseClip(*entity);
      return;
    }
  }
  field.stage().script().animate(*entity, static_cast<std::uint32_t>(animation));
}

} // namespace dwe::app
