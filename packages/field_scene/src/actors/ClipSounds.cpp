#include "actors/ClipSounds.hpp"

#include <CoreLog.hpp>
#include <FieldActor.hpp>
#include <ModelData.hpp>
#include <SceneComponents.hpp>
#include <SceneWorld.hpp>
#include <SpeciesBox.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "actors/FieldCast.hpp"
#include "camera/FieldCamera.hpp"
#include "scene/FieldCore.hpp"

namespace dwe::app {

namespace {

// A species' model is digimon/<species>/model (dwx: digimonSlug), digimon/<pack>/<name>/model for a
// species a pack adds (assets::ContentId::assetPath).
constexpr std::string_view SpeciesModelFolder = "digimon/";
constexpr std::string_view SpeciesModelName = "/model";
// The species a model draws (speciesModelOf the other way round), nothing for another model.
std::optional<std::string> speciesOfModel(std::string_view model) {
  if (!model.starts_with(SpeciesModelFolder) || !model.ends_with(SpeciesModelName)) {
    return std::nullopt;
  }
  model.remove_prefix(SpeciesModelFolder.size());
  model.remove_suffix(SpeciesModelName.size());
  std::string species{model};
  if (const std::size_t slash = species.find('/'); slash != std::string::npos) {
    species[slash] = ':';
  }
  return species;
}
// anim.c: tickAnimation: a clip's sound in bank 4 is the entity's own (stats.current.vabId).
constexpr std::uint8_t SpeciesSoundBank = 4;

} // namespace

void ClipSounds::setNpcSoundSlot(scene::Entity npc, std::int64_t slot) {
  const auto found = std::ranges::find(cast_.npcActors, npc, &FieldActor::entity);
  if (found == cast_.npcActors.end()) {
    return;
  }
  core::logDebug("[port:sound] entity {} vabId {}", static_cast<std::uint32_t>(npc), slot);
  (*found)->soundSlot = slot;
}

bool ClipSounds::offScreen(glm::vec3 point) const {
  // map.c: isTileOffScreen: off the 320 x 240 screen by more than 40 pixels to a side (x beyond
  // +-200 and y beyond +-160 from its centre), as fractions of the window.
  constexpr float MarginX = 40.0F / 320.0F;
  constexpr float MarginY = 40.0F / 240.0F;
  if (fieldCamera_.camera() == nullptr) {
    return false;
  }
  const std::optional<glm::vec2> fraction = fieldCamera_.worldToWindowFraction(point);
  return !fraction || fraction->x < -MarginX || fraction->x > 1.0F + MarginX ||
         fraction->y < -MarginY || fraction->y > 1.0F + MarginY;
}

void ClipSounds::playClipSounds(const FieldActor& actor) {
  const std::vector<assets::ClipSound> sounds = actor.player->takeSounds();
  if (sounds.empty() || sound_ == nullptr) {
    return;
  }
  const bool player = &actor == cast_.playerActor.get();
  const bool partner = &actor == cast_.partnerActor.get();
  // anim.c: tickAnimation plays them while isOnScreen is 1. The partner's and the NPCs' field
  // ticks work it out every frame (partner.c: partnerTickOverworld, overworld.c:
  // NPCEntityTickOverworld); the battle's (battle_tick.c) do not, so a fighter keeps its own.
  const bool shown = player || (actor.fighter ? actor.shownWhenHeld : onScreen(actor));
  if (!shown) {
    return;
  }
  for (const assets::ClipSound& cue : sounds) {
    // Bank 4 is the entity's own species bank (stats.current.vabId): slot 4 for the partner, the
    // battle's slot for a fighter (btl.c: loadBattleData) and the one an NPC kept from its last
    // battle.
    std::int64_t slot = cue.bank;
    if (cue.bank == SpeciesSoundBank) {
      slot = partner ? SpeciesSoundBank : actor.soundSlot;
    }
    // anim.c: tickAnimation plays the clip's sound on its tick (playSound logs it).
    sound_->playSound(slot, cue.sound);
  }
}

SpeciesBox ClipSounds::boxOf(const FieldActor& actor) const {
  const std::optional<std::string> species = speciesOfModel(actor.character.model.str());
  return species && speciesBox_ ? speciesBox_(*species).value_or(SpeciesBox{}) : SpeciesBox{};
}

bool ClipSounds::onScreen(const FieldActor& actor) const {
  const SpeciesBox size = boxOf(actor);
  const glm::vec3 at = core_.world.registry().get<scene::Transform>(actor.entity).position;
  return fieldCamera_.boxOnScreen(at, size.radius, size.height);
}

} // namespace dwe::app
