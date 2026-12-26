#include <CoreLog.hpp>
#include <Field.hpp>
#include <FieldGrid.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string_view>
#include <utility>

#include "motion/Bodies.hpp"
#include "motion/GroundMath.hpp"
#include "motion/GuestMotion.hpp"

namespace dwe::game::field {

namespace {

using scene::AnimationIntent;
using scene::Motion;
using scene::Transform;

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
  enterMapAt(map, assets::warpSpawn(*warp));
  auto queued = transition_.arrive();

  const glm::ivec3 offset = partnerSpawnOffset(
      warp->rotation, static_cast<std::int32_t>(std::lround(bodies_.rules.partner.spawnDistance)));
  const glm::vec3 position = assets::toWorldPosition(warp->spawn + offset);
  const assets::SpawnPoint spawn = assets::warpSpawn(*warp);
  const GroundSquare there{.centre = ground(position), .half = bodies_.rules.partner.mover.radius};
  const bool clearOfOthers = clearForPartner(*this, there, PlayerWho);
  if (fitsOnGrid(terrain_.collision(), position, bodies_.rules.partner.mover.radius) &&
      clearOfOthers) {
    scene::place(bodies_.world->registry().get<Transform>(bodies_.partner), position,
                 assets::yawOfDirection(spawn.position - position));
  }
  if (queued) {
    transition_.startScriptedMapChange(std::move(queued->first), queued->second);
  }
  placeGuestsNearHost(*this);
  return {};
}

void Field::enterMapAt(const assets::MapDocument& map, assets::SpawnPoint spawn,
                       std::optional<assets::SpawnPoint> partner) {
  terrain_.enter(map);
  npcs_.enterMap(map.npcs);
  stage_.figures().enter(map);
  stage_.pushes().clear();
  stage_.ride().clear();
  stage_.riders().clear();
  spawn.position = stage_.figures().besideFigures(spawn.position);
  actors_.spacing().yields() = false;
  triggers_.warps().refresh();
  stage_.camera().enter(map.camera);

  entt::registry& registry = bodies_.world->registry();
  // tamer.c: setupTamerOnWarp: the player at the spawn, turned its way, standing (animation 0).
  scene::place(registry.get<Transform>(bodies_.player), spawn.position, spawn.yaw);
  registry.get<AnimationIntent>(bodies_.player) = {};
  registry.get<AnimationIntent>(bodies_.partner) = {};
  // A clip a script started on the last map would carry them on through the new one's walls while
  // the script holds them: the curling match leaves both walking.
  stage_.script().stand(bodies_.player);
  stage_.script().stand(bodies_.partner);

  actors_.host().walk().target().clear();
  transition_.enter();
  triggers_.enter(spawn.position);
  actors_.host().lastCell() = assets::collisionCellAt(spawn.position);
  // map.c: loadMap starts the way back on the cell the player enters on (initializeTamerWaypoints).
  actors_.host().trail().enter(actors_.host().lastCell());
  actors_.partner().follow().trail().forget(originalPointOf(spawn.position));
  PartnerPlacement& placement = actors_.partner().placement();
  placement.stuckSeconds() = 0.0F;
  placement.makesRoom() = false;
  actors_.timing().playerFree() = false;
  actors_.timing().stopGlides();
  // main.c: initializeLoadedMap puts the partner back where the save left it. The original moves an
  // NPC it lands on off the map (or both characters to the exit); dwe puts a partner whose spot is
  // taken or off the grid next to the player instead.
  if (!partner || !placement.placeAt(*partner)) {
    placement.placeNearPlayer();
  }
  placement.teleports() = 0;
  if (stage_.holds().heldByScript()) {
    stage_.camera().holdAt(spawn.position);
  }
  actors_.spacing().releaseHandoff("map entry");
  placeGuestsNearHost(*this);
}

} // namespace dwe::game::field
