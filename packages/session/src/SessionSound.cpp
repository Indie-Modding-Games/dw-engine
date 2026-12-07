#include <AssetsSpeciesSounds.hpp>
#include <CoreLog.hpp>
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
  const Cue cue = resolved(slot, sound);
  effects_.play(cue.slot, cue.sound, folderOf(cue.slot));
}

std::optional<std::int64_t> SessionSound::playHeldSound(std::int64_t slot, std::int64_t sound) {
  const Cue cue = resolved(slot, sound);
  return effects_.playHeld(cue.slot, cue.sound, folderOf(cue.slot));
}

void SessionSound::stopHeldSound(std::int64_t held) {
  effects_.stopHeld(held);
}

BankChain SessionSound::folderOf(std::int64_t slot) {
  switch (slot) {
  case SystemSlot:
    return {std::string{SystemBank}};
  case SecondSystemSlot:
    return {std::string{SecondSystemBank}};
  case MapSlot: {
    std::optional<std::string> map = stage_.folder();
    return map ? BankChain{std::move(*map)} : BankChain{};
  }
  default:
    return species_.folders(slot);
  }
}

SessionSound::Cue SessionSound::resolved(std::int64_t slot, std::int64_t sound) {
  if (slot == SystemSlot || slot == SecondSystemSlot || slot == MapSlot) {
    return {.slot = slot, .sound = sound};
  }
  const assets::SpeciesSoundEvent* event =
      assets::speciesSoundEventAt(assets::SpeciesBodySlot, sound);
  if (event == nullptr || !event->shared || effects_.has(folderOf(slot), sound)) {
    return {.slot = slot, .sound = sound};
  }
  core::logDebug("[port:sound] species sound {} of slot {}: the shared one, slot {} sound {}",
                 event->key, slot, assets::SharedSoundSlot, *event->shared);
  return {.slot = assets::SharedSoundSlot, .sound = *event->shared};
}

void SessionSound::dropUnusedBanks() {
  std::set<std::string, std::less<>> used{std::string{SystemBank}, std::string{SecondSystemBank}};
  stage_.addUsed(used);
  species_.addUsed(used);
  effects_.keepOnly(used);
}

} // namespace dwe::session
