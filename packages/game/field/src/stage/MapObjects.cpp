#include <CoreLog.hpp>
#include <CoreMath.hpp>
#include <CoreMessage.hpp>
#include <MapDocument.hpp>
#include <MapObjects.hpp>

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>

#include "script_messages.hpp"

namespace dwe::game::field {

struct MapObjectTurn {
  enum class Kind : std::uint8_t { Hinge, Lift, SlideX, SlideZ, Lid };
  Kind kind = Kind::Hinge;
  // How far the whole turn goes, over how many frames.
  std::int32_t amount = 0;
  std::int32_t frames = 0;
  // The same way whatever the direction asked.
  bool oneWay = false;
  // Back at rest as soon as it ends: the script leaves the map through it.
  bool swingsBack = false;
};

namespace {

using Kind = MapObjectTurn::Kind;

constexpr std::int32_t HingeFrames = 32;
constexpr std::int32_t HingeAmount = 33 * HingeFrames;
constexpr std::int32_t SlideFrames = 9;
constexpr std::int32_t LiftAmount = 200 * SlideFrames;
constexpr std::int32_t SlideAmount = 30 * SlideFrames;
constexpr std::int32_t LidFrames = 20;
constexpr std::int32_t LidAmount = -110 * LidFrames;
constexpr std::int32_t LidOpen = -0x400;
// The one map whose sliding doors go along Z.
constexpr std::int32_t MapSlidingAlongZ = 0x81;
constexpr std::int32_t DoubleDoor = 10;
constexpr std::int32_t DoubleDoorWidth = 680;

// The movement each door model has in the original (map_object.c: tickRotateDoor).
std::optional<MapObjectTurn> originalTurn(std::int32_t model, bool alongZ) {
  const Kind slide = alongZ ? Kind::SlideZ : Kind::SlideX;
  switch (model) {
  case 0:
    return MapObjectTurn{.kind = Kind::Hinge, .amount = -HingeAmount, .frames = HingeFrames};
  case 9:
  case 10:
  case 11:
  case 12:
  case 13:
  case 16:
  case 17:
  case 18:
  case 19:
    return MapObjectTurn{
        .kind = Kind::Hinge, .amount = HingeAmount, .frames = HingeFrames, .swingsBack = true};
  case 14:
  case 15:
    return MapObjectTurn{.kind = Kind::Hinge, .amount = HingeAmount, .frames = HingeFrames};
  case 5:
  case 31:
  case 32:
    return MapObjectTurn{.kind = Kind::Lift, .amount = LiftAmount, .frames = SlideFrames};
  case 21:
  case 22:
  case 24:
  case 27:
  case 29:
    return MapObjectTurn{
        .kind = slide, .amount = SlideAmount, .frames = SlideFrames, .oneWay = true};
  case 20:
  case 23:
  case 25:
  case 28:
  case 30:
    return MapObjectTurn{
        .kind = slide, .amount = -SlideAmount, .frames = SlideFrames, .oneWay = true};
  case 26:
    return MapObjectTurn{.kind = Kind::Lid, .amount = LidAmount, .frames = LidFrames};
  default:
    return std::nullopt;
  }
}

MapObjectTurn packTurn(const assets::MapDoorTurn& turn) {
  using Movement = assets::MapDoorTurn::Movement;
  switch (turn.movement) {
  case Movement::Lift:
    return {.kind = Kind::Lift, .amount = turn.amount, .frames = SlideFrames};
  case Movement::SlideX:
    return {.kind = Kind::SlideX, .amount = turn.amount, .frames = SlideFrames};
  case Movement::SlideZ:
    return {.kind = Kind::SlideZ, .amount = turn.amount, .frames = SlideFrames};
  case Movement::Hinge:
    break;
  }
  return {.kind = Kind::Hinge, .amount = turn.amount, .frames = HingeFrames};
}

void move(MapObject3D& object, Kind kind, std::int32_t by) {
  switch (kind) {
  case Kind::Hinge:
    object.rotation += by;
    break;
  case Kind::Lift:
    object.place.y -= by; // the original's Y points down
    break;
  case Kind::SlideX:
    object.place.x += by;
    break;
  case Kind::SlideZ:
    object.place.z += by;
    break;
  case Kind::Lid:
    object.tilt = std::clamp(object.tilt + by, LidOpen, 0);
    break;
  }
}

} // namespace

glm::mat4 MapObject3D::transform() const {
  const glm::mat4 placed =
      glm::translate(glm::mat4{1.0F}, core::fromOriginalAxes(glm::vec3{place}));
  // Turning the axes over leaves a turn round X as it is.
  const glm::mat4 tilted =
      glm::rotate(placed, -assets::yawFromOriginal(tilt), glm::vec3{1.0F, 0.0F, 0.0F});
  return glm::rotate(tilted, assets::yawFromOriginal(rotation), glm::vec3{0.0F, 1.0F, 0.0F});
}

void MapObjects::place(const Place& at) {
  objects_.clear();
  turns_.assign(at.turns.begin(), at.turns.end());
  originalMap_ = at.originalMap;
  turned_ = 0;
  if (at.doors == nullptr) {
    return;
  }
  for (const assets::MapDoor& door : at.doors->doors) {
    if (!door.modelId) {
      objects_.emplace_back(std::nullopt);
      continue;
    }
    objects_.emplace_back(MapObject3D{.model = *door.modelId,
                                      .place = door.position,
                                      .rotation = door.rotation,
                                      .rest = door.rotation});
  }
  core::logDebug(
      "{}", core::formatMessage(script_messages::MapObjects, at.doors->index, objects_.size()));
}

std::optional<MapObject3D> MapObjects::otherLeaf(const MapObject3D& object) {
  if (object.model != DoubleDoor) {
    return std::nullopt;
  }
  MapObject3D leaf = object;
  leaf.place.z += object.rest < 0 ? -DoubleDoorWidth : DoubleDoorWidth;
  leaf.rotation = -object.rotation;
  return leaf;
}

std::optional<MapObjectTurn> MapObjects::turnOf(std::size_t slot) const {
  const auto given = std::ranges::find_if(
      turns_, [&](const assets::MapDoorTurn& turn) { return std::cmp_equal(turn.index, slot); });
  return given != turns_.end()
             ? packTurn(*given)
             : originalTurn(objects_.at(slot)->model, originalMap_ == MapSlidingAlongZ);
}

bool MapObjects::turnByScript(std::int64_t slot, std::int64_t direction) {
  if (slot < 0 || std::cmp_greater_equal(slot, objects_.size()) ||
      !objects_.at(static_cast<std::size_t>(slot))) {
    core::logDebug("{}", core::formatMessage(script_messages::NoMapObject, slot));
    return true;
  }
  const auto at = static_cast<std::size_t>(slot);
  MapObject3D& object = *objects_.at(at);
  const std::optional<MapObjectTurn> turn = turnOf(at);
  if (!turn) {
    // The original's turn of such a model never ends.
    core::logDebug("{}", core::formatMessage(script_messages::NoTurn, slot, object.model));
    return true;
  }
  const std::int32_t frame = ++turned_;
  const bool over = frame > turn->frames;
  if (!over) {
    const std::int32_t step =
        (turn->amount * frame / turn->frames) - (turn->amount * (frame - 1) / turn->frames);
    move(object, turn->kind, turn->oneWay ? step : step * static_cast<std::int32_t>(direction));
  }
  // A lid ends with its last frame, the others one after it.
  if (!over && (turn->kind != Kind::Lid || frame < turn->frames)) {
    return false;
  }
  turned_ = 0;
  if (turn->swingsBack) {
    object.rotation = object.rest;
  }
  return true;
}

} // namespace dwe::game::field
