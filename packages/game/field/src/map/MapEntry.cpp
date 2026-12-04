#include <dwe/core/log.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/game/field/grid.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <numbers>
#include <optional>
#include <string_view>
#include <utility>

#include "motion/GroundMath.hpp"

namespace dwe::game::field {

namespace {

using scene::AnimationIntent;
using scene::Motion;
using scene::Transform;

// tamer.c: getMapRotation rounds the camera's heading to 512 of the original's 4096: an eighth of a
// turn.
constexpr float CameraHeadingStep = Turn / 8.0F;
// The ground directions at each eighth of a turn from +X toward +Z, exact so that straight moves
// stay on their line.
constexpr float Diagonal = std::numbers::sqrt2_v<float> / 2.0F;
constexpr std::array<glm::vec3, 8> HeadingDirections{{{1.0F, 0.0F, 0.0F},
                                                      {Diagonal, 0.0F, Diagonal},
                                                      {0.0F, 0.0F, 1.0F},
                                                      {-Diagonal, 0.0F, Diagonal},
                                                      {-1.0F, 0.0F, 0.0F},
                                                      {-Diagonal, 0.0F, -Diagonal},
                                                      {0.0F, 0.0F, -1.0F},
                                                      {Diagonal, 0.0F, -Diagonal}}};

// tamer.c: loadMapEntities puts the partner 200 units toward the cardinal direction behind the
// player, in the original's axes, by bands of the player's rotation.
glm::ivec3 partnerSpawnOffset(std::int32_t rotation, std::int32_t distance) {
  rotation = ((rotation % 4096) + 4096) % 4096;
  if (rotation <= 0x200 || rotation > 0xE00) {
    return {0, 0, distance};
  }
  if (rotation <= 0x600) {
    return {distance, 0, 0};
  }
  if (rotation <= 0xA00) {
    return {0, 0, -distance};
  }
  return {-distance, 0, 0};
}

} // namespace

core::Result<void> Field::enterMap(const assets::MapDocument& map, std::int32_t exit) {
  const assets::MapWarp* warp = map.warp(exit);
  if (warp == nullptr) {
    return core::fail(std::format("map '{}' has no exit {}", map.id, exit));
  }
  const bool walked = leavingWalks_;
  auto queued = std::exchange(queuedChange_, std::nullopt);
  enterMapAt(map, assets::warpSpawn(*warp));
  shadeHeld_ = false;
  fadeInSeconds_ = 0.0F;
  fadeInFrames_ = rules_.transition.fadeInFrames;
  fadeInHolds_ = walked;
  leavingWalks_ = true;

  const glm::ivec3 offset = partnerSpawnOffset(
      warp->rotation, static_cast<std::int32_t>(std::lround(rules_.partner.spawnDistance)));
  const glm::vec3 position = assets::toWorldPosition(warp->spawn + offset);
  const assets::SpawnPoint spawn = assets::warpSpawn(*warp);
  const GroundSquare there{.centre = ground(position), .half = rules_.partner.mover.radius};
  const bool clearOfOthers = std::ranges::none_of(
      bodies(), [&](const Body& body) { return body.who != 1 && overlaps(there, squareOf(body)); });
  if (fitsOnGrid(collision_, position, rules_.partner.mover.radius) && clearOfOthers) {
    scene::place(world_->registry().get<Transform>(partner_), position,
                 assets::yawOfDirection(spawn.position - position));
  }
  if (queued) {
    startScriptedMapChange(std::move(queued->first), queued->second);
  }
  placeOtherPlayersNearHost();
  return {};
}

void Field::enterMapAt(const assets::MapDocument& map, assets::SpawnPoint spawn,
                       std::optional<assets::SpawnPoint> partner) {
  mapId_ = map.id;
  collision_ = map.collision;
  fixMapCollision(collision_, mapId_, collisionFixes_);
  mapCollision_ = collision_;
  extraToiletCells_.clear();
  placeExtraToilets();
  regions_ = map.regions;
  warps_ = map.warps;
  npcs_.enterMap(map.npcs);
  playerYieldsToNpcs_ = false;
  refreshScriptWarps();
  const glm::vec3 view =
      assets::toWorldPosition(map.camera.reference) - assets::toWorldPosition(map.camera.viewpoint);
  // tamer.c: tamerTickWalkingState adds the d-pad's direction to the camera's heading rounded to an
  // eighth of a turn (getMapRotation), so "up" goes the same way on every map with a camera turned
  // a little. The original rounds negative headings toward zero; this rounds to the nearest
  // (apps/docs/reference/field.md).
  const float heading =
      glm::length(ground(view)) > 0.0F ? std::atan2(view.z, view.x) : -Turn / 4.0F;
  const auto eighth = static_cast<std::size_t>((std::lround(heading / CameraHeadingStep) + 8) % 8);
  assert(eighth < HeadingDirections.size());
  cameraForward_ = HeadingDirections[eighth];
  cameraView_ =
      glm::length(ground(view)) > 0.0F ? glm::normalize(ground(view)) : ground(cameraForward_);

  entt::registry& registry = world_->registry();
  // tamer.c: setupTamerOnWarp: the player at the spawn, turned its way, standing (animation 0).
  scene::place(registry.get<Transform>(player_), spawn.position, spawn.yaw);
  registry.get<AnimationIntent>(player_) = {};
  registry.get<AnimationIntent>(partner_) = {};

  moveTarget_.reset();
  path_.clear();
  pathStallSeconds_ = 0.0F;
  leaving_.reset();
  leavingSeconds_ = 0.0F;
  pendingChange_.reset();
  waitingForMap_ = false;
  choice_.reset();
  choiceWarps_.clear();
  choiceVanilla_ = nullptr;
  stayedStepCells_.clear();
  changeTarget_.clear();
  fadeInSeconds_.reset();
  triggerSteps_.clear();
  // The original has no guard against warping again at once; its spawns are never on triggers.
  // Remembering the value under the spawn makes a trigger fire only when stepped onto.
  lastPlayerCell_ = assets::collisionCellAt(spawn.position);
  // map.c: loadMap starts the way back on the cell the player enters on (initializeTamerWaypoints).
  playerTrail_.enter(lastPlayerCell_);
  lastTrigger_ = collision_.trigger(assets::originalCellAt(spawn.position)).value_or(0);
  follow_.forgetTrail(originalPointOf(spawn.position));
  partnerStuckSeconds_ = 0.0F;
  partnerMakesRoom_ = false;
  freeTick_ = false;
  playerGlide_.on = false;
  partnerGlide_.on = false;
  // main.c: initializeLoadedMap puts the partner back where the save left it. The original moves an
  // NPC it lands on off the map (or both characters to the exit); dwe puts a partner whose spot is
  // taken or off the grid next to the player instead.
  if (!partner || !placePartnerAt(*partner)) {
    placePartnerNearPlayer();
  }
  partnerTeleports_ = 0;
  cameraRest_.reset();
  if (scriptHeld_) {
    scriptCamera_ = spawn.position;
  }
  releaseHandoff("map entry");
  placeOtherPlayersNearHost();
}

void Field::startPlay() {
  core::logDebug("[port:field] main (main.c:3494): play starts on {}: fadeFromBlack({}), the "
                 "player free",
                 mapId_, rules_.transition.startFadeInFrames);
  shadeHeld_ = false;
  fadeInSeconds_ = 0.0F;
  fadeInFrames_ = rules_.transition.startFadeInFrames;
  fadeInHolds_ = false;
}

void Field::holdShade(std::int32_t shade) {
  fadeInSeconds_.reset();
  fadeProgress_ = shade;
  shadeHeld_ = true;
}

void Field::releaseShade() {
  if (!std::exchange(shadeHeld_, false) || leaving_ || pendingChange_ || waitingForMap_) {
    return;
  }
  core::logDebug("[port:field] fadeFromBlack (fade.c): no map change follows the held fade, the "
                 "screen fades back in over {} frames",
                 rules_.transition.fadeInFrames);
  fadeInSeconds_ = 0.0F;
  fadeInFrames_ = rules_.transition.fadeInFrames;
  fadeInHolds_ = false;
}

void Field::walkOut(float seconds) {
  // tamer.c: tamerTickChangeMap plays the walk animation while the screen fades out and tests no
  // collision: the root motion carries the player on the way it faces.
  auto& transform = world_->registry().get<Transform>(player_);
  if (leavingWalks_) {
    transform.position += assets::forwardOfYaw(transform.yaw) * (rules_.player.walkSpeed * seconds);
    world_->registry().get<AnimationIntent>(player_) = {.motion = Motion::Walk, .speedScale = 1.0F};
  } else {
    world_->registry().get<AnimationIntent>(player_) = {};
  }
  leavingSeconds_ += seconds;
  // The new map loads when FADE_OUT_CURRENT reaches 20.
  if (fadeFrame(leavingSeconds_) >= rules_.transition.fadeOutFrames) {
    pendingChange_ = std::exchange(leaving_, std::nullopt);
  }
}

std::int32_t Field::fadeFrame(float seconds) const {
  // A little slack, so that ticks adding up to a frame's length land on that frame despite
  // rounding.
  constexpr float Slack = 1e-3F;
  return 1 +
         static_cast<std::int32_t>(std::floor((seconds / rules_.transition.frameSeconds) + Slack));
}

float Field::fadeLevel() const {
  const TransitionRules& transition = rules_.transition;
  if (leaving_) {
    return shadeDarkness(transition,
                         fadeOutShade(transition, fadeFrame(leavingSeconds_), leavingFrom_));
  }
  if (pendingChange_ || waitingForMap_) {
    // The frame that loads the new map already draws the fade in's first shade.
    return shadeDarkness(transition, fadeInShade(transition, 1));
  }
  if (fadeInSeconds_) {
    return shadeDarkness(transition,
                         fadeInShade(transition, fadeFrame(*fadeInSeconds_), fadeInFrames_));
  }
  if (shadeHeld_ && fadeProgress_) {
    return shadeDarkness(transition, *fadeProgress_);
  }
  return 0.0F;
}

std::optional<std::string_view> Field::mapNameShown() const {
  // tamer.c: tamerTickChangeMap adds the name on frame 10 of the fade out and changeMap's frame
  // removes it.
  const bool shown = leavingShowsName_ &&
                     ((leaving_ && fadeFrame(leavingSeconds_) >= rules_.transition.nameFrame) ||
                      pendingChange_ || waitingForMap_);
  if (!shown) {
    return std::nullopt;
  }
  return std::string_view{changeTarget_};
}

void Field::startScriptedMapChange(MapChange change, bool showName) {
  core::logDebug("[port:field] scriptTickChangeMap (map.c:5277): to {} exit {}, name {}, queued {}",
                 change.map, change.exit, showName, waitingForMap_);
  if (waitingForMap_) {
    queuedChange_ = std::pair{std::move(change), showName};
    return;
  }
  pendingChange_.reset();
  leave(std::move(change));
  leavingWalks_ = false;
  leavingShowsName_ = showName;
  fadeInSeconds_.reset();
  choice_.reset();
}

std::optional<MapChange> Field::takeMapChange() {
  if (!pendingChange_) {
    return std::nullopt;
  }
  waitingForMap_ = true;
  return std::exchange(pendingChange_, std::nullopt);
}

bool Field::exitOpen(const MapChange& change) {
  if (exitsHeld_) {
    core::logDebug("[field] exits held: {} cell {} to {} stays closed", mapId_, change.trigger,
                   change.map);
    exitClosedNow_ = true;
    return false;
  }
  if (!exitFilter_ || exitFilter_(mapId_, change.map)) {
    return true;
  }
  core::logDebug("[port:field] exit filter: {} cell {} to {} exit {} stays closed", mapId_,
                 change.trigger, change.map, change.exit);
  closedExit_ = change;
  exitClosedNow_ = true;
  return false;
}

std::optional<std::int32_t> Field::shadeNow() const {
  // fade.c: FADE_PROGRESS holds the running fade in's shade, or the one the last fade ended on.
  if (fadeInSeconds_) {
    return fadeInShade(rules_.transition, std::min(fadeFrame(*fadeInSeconds_), fadeInFrames_),
                       fadeInFrames_);
  }
  return fadeProgress_;
}

void Field::tickFadeIn(float seconds) {
  if (!fadeInSeconds_) {
    return;
  }
  *fadeInSeconds_ += seconds;
  if (fadeFrame(*fadeInSeconds_) > fadeInFrames_) {
    endFadeIn();
  }
}

void Field::endFadeIn() {
  fadeProgress_ = fadeInShade(rules_.transition, fadeInFrames_, fadeInFrames_);
  fadeInSeconds_.reset();
}

void Field::leave(MapChange change) {
  leavingFrom_ = shadeNow();
  shadeHeld_ = false;
  leaving_ = std::move(change);
  leavingSeconds_ = 0.0F;
  leavingWalks_ = true;
  leavingShowsName_ = true;
  changeTarget_ = leaving_->map;
  moveTarget_.reset();
  path_.clear();
}

} // namespace dwe::game::field
