#include <CoreLog.hpp>
#include <NpcRoster.hpp>

#include <algorithm>
#include <cstddef>

namespace dwe::game::field {

namespace {

using scene::AnimationIntent;
using scene::Transform;

void removeAt(scene::World& world, std::vector<NpcOnMap>& npcs, std::size_t index) {
  world.destroy(npcs[index].entity);
  npcs.erase(npcs.begin() + static_cast<std::ptrdiff_t>(index));
}

} // namespace

void NpcRoster::enterMap(std::span<const assets::MapNpc> records) {
  core::logDebug("[port:npc] removeMapEntities (overworld.c:1180): {} NPCs off, {} records on the "
                 "new map (loadMapDigimon, overworld.c:1026)",
                 npcs_.size(), records.size());
  while (!npcs_.empty()) {
    removeAt(*world_, npcs_, npcs_.size() - 1);
  }
  records_.assign(records.begin(), records.end());
}

const assets::MapNpc* NpcRoster::record(std::size_t slot) const {
  return slot < records_.size() ? &records_[slot] : nullptr;
}

bool NpcRoster::spawn(const NpcSpawn& spawn, const NpcSnapshot* as) {
  const assets::MapNpc* record = this->record(spawn.slot);
  if (record == nullptr) {
    core::logError("[port:npc] scriptSetDigimon (overworld.c:1093): slot {} past the map's {} NPC "
                   "records",
                   spawn.slot, records_.size());
    return false;
  }
  if (record->typeId != spawn.species) {
    core::logDebug("[port:npc] scriptSetDigimon (overworld.c:1095): slot {} holds species {}, not "
                   "{}; nothing spawned",
                   spawn.slot, record->typeId, spawn.species);
    return false;
  }
  NpcOnMap npc{.slot = spawn.slot,
               .scriptId = record->scriptId,
               .half = spawn.radius,
               .autotalk = spawn.autotalk,
               .solid = record->currentHp != 0};
  const auto old = std::ranges::find(npcs_, spawn.slot, &NpcOnMap::slot);
  if (old != npcs_.end()) {
    // The path's progress belongs to the slot (MAP_DIGIMON_TABLE), not to the entity.
    npc.activeSection = old->activeSection;
    npc.hasTarget = old->hasTarget;
    npc.waitSeconds = old->waitSeconds;
    npc.target = old->target;
    npc.motion = old->motion;
    removeAt(*world_, npcs_, static_cast<std::size_t>(old - npcs_.begin()));
  }
  if (as != nullptr) {
    npc = as->npc;
  }
  npc.entity = world_->create();
  entt::registry& registry = world_->registry();
  auto& transform = registry.emplace<Transform>(npc.entity);
  if (as != nullptr) {
    transform = as->stood;
  } else {
    scene::place(transform, assets::toWorldPosition(record->position),
                 assets::yawFromOriginal(record->rotation.y));
  }
  registry.emplace<scene::ModelRef>(npc.entity, spawn.model);
  registry.emplace<AnimationIntent>(npc.entity, AnimationIntent{.motion = npc.motion});
  registry.emplace<NpcTag>(npc.entity, record->scriptId);
  core::logDebug("[port:npc] scriptSetDigimon (overworld.c:1093): slot {} species {} script id {} "
                 "at ({}, {}) autotalk {} model {} radius {}",
                 spawn.slot, spawn.species, record->scriptId, record->position.x,
                 record->position.z, spawn.autotalk, spawn.model, spawn.radius);
  const auto place = std::ranges::upper_bound(npcs_, spawn.slot, {}, &NpcOnMap::slot);
  npcs_.insert(place, npc);
  return true;
}

bool NpcRoster::unload(std::int32_t scriptId) {
  const auto found = std::ranges::find(npcs_, scriptId, &NpcOnMap::scriptId);
  if (found == npcs_.end()) {
    core::logDebug("[port:npc] scriptUnloadEntity (overworld.c:1142): no NPC with script id {}",
                   scriptId);
    return false;
  }
  core::logDebug("[port:npc] scriptUnloadEntity (overworld.c:1142): script id {} (slot {}) off",
                 scriptId, found->slot);
  removeAt(*world_, npcs_, static_cast<std::size_t>(found - npcs_.begin()));
  return true;
}

std::optional<scene::Entity> NpcRoster::entityOf(std::int32_t scriptId) const {
  const auto* npc = find(scriptId);
  return npc != nullptr ? std::optional{npc->entity} : std::nullopt;
}

std::optional<glm::vec3> NpcRoster::positionOf(std::int32_t scriptId) const {
  const auto* npc = find(scriptId);
  return npc != nullptr ? std::optional{world_->registry().get<Transform>(npc->entity).position}
                        : std::nullopt;
}

const assets::MapNpc* NpcRoster::recordOf(std::int32_t scriptId) const {
  const auto* npc = find(scriptId);
  return npc != nullptr ? record(npc->slot) : nullptr;
}

std::optional<std::size_t> NpcRoster::instanceOf(std::int32_t scriptId) const {
  const auto* npc = find(scriptId);
  return npc != nullptr ? std::optional{FirstNpcInstance + npc->slot} : std::nullopt;
}

std::optional<scene::Entity> NpcRoster::entityAt(std::size_t slot) const {
  const auto* npc = findSlot(slot);
  return npc != nullptr ? std::optional{npc->entity} : std::nullopt;
}

std::optional<glm::vec3> NpcRoster::positionAt(std::size_t slot) const {
  const auto* npc = findSlot(slot);
  return npc != nullptr ? std::optional{world_->registry().get<Transform>(npc->entity).position}
                        : std::nullopt;
}

bool NpcRoster::unloadAt(std::size_t slot, NpcSnapshot* stood) {
  const auto found = std::ranges::find(npcs_, slot, &NpcOnMap::slot);
  if (found == npcs_.end()) {
    return false;
  }
  core::logDebug("[port:npc] scriptUnloadEntity (overworld.c:1142): slot {} (script id {}) off",
                 slot, found->scriptId);
  if (stood != nullptr) {
    *stood = {.npc = *found, .stood = world_->registry().get<Transform>(found->entity)};
  }
  removeAt(*world_, npcs_, static_cast<std::size_t>(found - npcs_.begin()));
  return true;
}

std::optional<std::size_t> NpcRoster::slotOf(scene::Entity entity) const {
  const auto found = std::ranges::find(npcs_, entity, &NpcOnMap::entity);
  return found != npcs_.end() ? std::optional{found->slot} : std::nullopt;
}

std::vector<NpcBody> NpcRoster::bodies() const {
  std::vector<NpcBody> bodies;
  for (const NpcOnMap& npc : npcs_) {
    if (npc.solid) {
      bodies.push_back({.scriptId = npc.scriptId, .entity = npc.entity, .half = npc.half});
    }
  }
  return bodies;
}

} // namespace dwe::game::field
