#include <CoreLog.hpp>
#include <NpcOrders.hpp>

#include <utility>

namespace dwe::game::story {

namespace {

constexpr std::int64_t AutotalkOn = 1;

bool isCharacter(std::int64_t entity) {
  return entity == PlayerEntity || entity == PartnerEntity;
}

} // namespace

NpcOrders::NpcOrders(NpcPort& npcs, std::function<void()> freeze)
    : npcs_{&npcs}, freeze_{std::move(freeze)} {}

core::Result<void> NpcOrders::loadSpeciesModel(std::string_view species) {
  core::logDebug("[port:story] load_species_model (script_interp.c:1311, scriptLoadModel :2561): "
                 "species {}",
                 species);
  npcs_->loadSpeciesModel(species);
  return {};
}

core::Result<void> NpcOrders::unloadSpeciesModel(std::string_view species) {
  // script_interp.c: scriptUnloadModel: a species not loaded is ignored.
  core::logDebug("[port:story] unload_species_model (unloadDigimonModel, overworld.c:1151): "
                 "species {}",
                 species);
  npcs_->unloadSpeciesModel(species);
  return {};
}

core::Result<void> NpcOrders::spawnNpc(std::int64_t species, std::int64_t slot,
                                       std::int64_t autotalk) {
  // script_interp.c:1315: scriptPauseGame(0xff) before scriptSetDigimon.
  freeze_();
  // overworld.c: scriptSetDigimon keeps the byte: only 1 touches without confirm (tamer.c:669).
  const bool spawned = npcs_->spawnNpc(species, slot, autotalk == AutotalkOn);
  core::logDebug(
      "[port:story] spawn_npc (script_interp.c:1315): species {} slot {} autotalk {}: {}", species,
      slot, autotalk, spawned ? "spawned" : "not spawned");
  return {};
}

core::Result<void> NpcOrders::unloadEntity(std::int64_t entity) {
  // script_interp.c:1321: scriptPauseGame(0xff) before scriptUnloadEntity.
  freeze_();
  if (isCharacter(entity)) {
    // The original hides the player or the partner too; no script on the disc does it.
    core::logWarning("[port:story] unload_entity (script_interp.c:1321): entity {} is the player "
                     "or the partner; it stays",
                     entity);
    return {};
  }
  npcs_->unloadNpc(entity);
  return {};
}

core::Result<void> NpcOrders::setAutotalk(std::int64_t entity, std::int64_t enabled) {
  // script_interp.c:1998: the player and the partner (entity ids below 2) are skipped.
  if (isCharacter(entity)) {
    core::logDebug("[port:story] set_autotalk (script_interp.c:1998): entity {} skipped", entity);
    return {};
  }
  npcs_->setAutotalk(entity, enabled == AutotalkOn);
  return {};
}

void NpcOrders::named(std::int64_t character) {
  if (character < FirstSystemOwner && !isCharacter(character) && character >= 0) {
    npcs_->bringBack(character);
  }
}

void NpcOrders::holdOwner(std::int64_t owner) {
  if (owner >= FirstSystemOwner || isCharacter(owner) || owner < 0) {
    return;
  }
  const bool held = npcs_->holdNpc(owner, true);
  core::logDebug("[port:story] scriptPauseGame (script_interp.c:2754): owner {} held: {}", owner,
                 held);
}

void NpcOrders::releaseAll() {
  core::logDebug("[port:story] tickScript (script_interp.c:638): every NPC moves again");
  npcs_->holdAllNpcs(false);
}

void NpcOrders::holdAll() {
  core::logDebug("[port:story] tickScript (script_interp.c:1944): every NPC held");
  npcs_->holdAllNpcs(true);
}

} // namespace dwe::game::story
