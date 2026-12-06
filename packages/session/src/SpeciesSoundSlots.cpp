#include <CoreLog.hpp>
#include <SpeciesSoundSlots.hpp>

#include <utility>

namespace dwe::session {

namespace {

constexpr std::int64_t PartnerVoiceSlot = 3;
constexpr std::int64_t PartnerSlot = 4;
constexpr std::int64_t FirstEnemySlot = 5;
constexpr std::int64_t LastEnemySlot = 7;

} // namespace

SpeciesSoundSlots::SpeciesSoundSlots(const assets::VirtualFileSystem* files) : banks_(files) {}

void SpeciesSoundSlots::attachPartner(std::function<std::string()> species) {
  partnerSpecies_ = std::move(species);
}

bool SpeciesSoundSlots::keepPartnerBank(std::int64_t slot, std::optional<std::string> species) {
  if (slot != PartnerVoiceSlot && slot != PartnerSlot) {
    return false;
  }
  core::logDebug("[port:sound] loadVLALL (sound_async.c:269): slot {} keeps {}", slot,
                 species.value_or("the partner's banks"));
  keptPartnerBanks_.at(static_cast<std::size_t>(slot - PartnerVoiceSlot)) = std::move(species);
  return true;
}

void SpeciesSoundSlots::useEnemyBanks(std::span<const std::string> species) {
  // btl.c: loadBattleData loads only the slots of the enemies there are; the others keep theirs.
  for (std::size_t index = 0; index < enemyBanks_.size() && index < species.size(); ++index) {
    enemyBanks_.at(index) = banks_.folder(species[index], false);
    core::logDebug("[port:sound] readVBALLSection (sound_async.c:217): slot {} species {} "
                   "bank={}",
                   FirstEnemySlot + static_cast<std::int64_t>(index), species[index],
                   enemyBanks_.at(index).value_or("none"));
  }
}

void SpeciesSoundSlots::useAllyBanks(std::span<const std::string> species) {
  for (std::size_t index = 0; index < allyBanks_.size(); ++index) {
    allyBanks_.at(index) =
        index < species.size() ? banks_.folder(species[index], false) : std::nullopt;
  }
}

bool SpeciesSoundSlots::useSpeciesBank(std::int64_t slot, std::int32_t type) {
  if (slot < FirstEnemySlot || slot > LastEnemySlot) {
    return false;
  }
  std::optional<std::string>& bank =
      enemyBanks_.at(static_cast<std::size_t>(slot - FirstEnemySlot));
  bank = banks_.folderOfType(type);
  core::logDebug("[port:sound] readVBALLSection (sound_async.c:217): slot {} type {} bank={}", slot,
                 type, bank.value_or("none"));
  return true;
}

std::optional<std::string> SpeciesSoundSlots::folder(std::int64_t slot) {
  if (slot == PartnerVoiceSlot || slot == PartnerSlot) {
    const std::optional<std::string>& kept =
        keptPartnerBanks_.at(static_cast<std::size_t>(slot - PartnerVoiceSlot));
    if (kept) {
      return banks_.folder(*kept, slot == PartnerVoiceSlot);
    }
    if (!partnerSpecies_) {
      return std::nullopt;
    }
    return banks_.folder(partnerSpecies_(), slot == PartnerVoiceSlot);
  }
  if (slot >= FirstEnemySlot && slot <= LastEnemySlot) {
    return enemyBanks_.at(static_cast<std::size_t>(slot - FirstEnemySlot));
  }
  const std::int64_t ally = slot - FirstAllySoundSlot;
  if (ally >= 0 && std::cmp_less(ally, allyBanks_.size())) {
    return allyBanks_.at(static_cast<std::size_t>(ally));
  }
  return std::nullopt;
}

void SpeciesSoundSlots::addUsed(std::set<std::string, std::less<>>& used) {
  for (std::int64_t slot = PartnerVoiceSlot; slot <= LastEnemySlot; ++slot) {
    if (std::optional<std::string> found = folder(slot)) {
      used.insert(std::move(*found));
    }
  }
  for (const std::optional<std::string>& ally : allyBanks_) {
    if (ally) {
      used.insert(*ally);
    }
  }
}

} // namespace dwe::session
