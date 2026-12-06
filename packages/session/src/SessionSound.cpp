#include <SessionSound.hpp>

#include <set>
#include <utility>

namespace dwe::session {

namespace {

constexpr std::int64_t SystemSlot = 0;
constexpr std::int64_t SecondSystemSlot = 1;
constexpr std::int64_t MapSlot = 8;
constexpr std::string_view SystemBank = "sound/ss";
constexpr std::string_view SecondSystemBank = "sound/sl";

} // namespace

SessionSound::SessionSound(audio::Audio& audio, const assets::VirtualFileSystem& files)
    : stage_(&files), species_(&files), effects_(&audio, &files) {}

void SessionSound::enterMap(std::string_view mapId) {
  stage_.enterMap(mapId);
  dropUnusedBanks();
}

void SessionSound::useSceneBank(std::optional<std::int32_t> soundId) {
  stage_.useScene(soundId);
  dropUnusedBanks();
}

void SessionSound::startBattleBank() {
  stage_.startBattle();
  dropUnusedBanks();
}

void SessionSound::endBattleBank(bool won) {
  stage_.endBattle(won);
  dropUnusedBanks();
}

void SessionSound::attachPartner(std::function<std::string()> species) {
  species_.attachPartner(std::move(species));
}

void SessionSound::keepPartnerBank(std::int64_t slot, std::optional<std::string> species) {
  if (species_.keepPartnerBank(slot, std::move(species))) {
    dropUnusedBanks();
  }
}

void SessionSound::useEnemyBanks(std::span<const std::string> species) {
  species_.useEnemyBanks(species);
  dropUnusedBanks();
}

void SessionSound::useAllyBanks(std::span<const std::string> species) {
  species_.useAllyBanks(species);
  dropUnusedBanks();
}

void SessionSound::useSpeciesBank(std::int64_t slot, std::int32_t type) {
  if (species_.useSpeciesBank(slot, type)) {
    dropUnusedBanks();
  }
}

void SessionSound::playSound(std::int64_t slot, std::int64_t sound) {
  effects_.play(slot, sound, folderOf(slot));
}

std::optional<std::int64_t> SessionSound::playHeldSound(std::int64_t slot, std::int64_t sound) {
  return effects_.playHeld(slot, sound, folderOf(slot));
}

void SessionSound::stopHeldSound(std::int64_t held) {
  effects_.stopHeld(held);
}

std::optional<std::string> SessionSound::folderOf(std::int64_t slot) {
  switch (slot) {
  case SystemSlot:
    return std::string{SystemBank};
  case SecondSystemSlot:
    return std::string{SecondSystemBank};
  case MapSlot:
    return stage_.folder();
  default:
    return species_.folder(slot);
  }
}

void SessionSound::dropUnusedBanks() {
  std::set<std::string, std::less<>> used{std::string{SystemBank}, std::string{SecondSystemBank}};
  stage_.addUsed(used);
  species_.addUsed(used);
  effects_.keepOnly(used);
}

} // namespace dwe::session
