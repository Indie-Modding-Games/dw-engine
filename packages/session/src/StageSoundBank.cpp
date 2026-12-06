#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <SessionMessages.hpp>
#include <StageSoundBank.hpp>

#include <format>
#include <utility>

namespace dwe::session {

namespace {

// The battle bank (sound_async.c: loadSB), which a battle loads into slot 8.
constexpr std::string_view BattleBank = "sound/sb";

std::string bankFolderOf(std::int32_t soundId) {
  return std::format("sound/esall/{:03}", soundId);
}

} // namespace

StageSoundBank::StageSoundBank(const assets::VirtualFileSystem* files) : files_(files) {}

void StageSoundBank::readMaps() {
  mapsRead_ = true;
  if (auto maps = assets::loadMapTable(*files_); maps) {
    maps_ = std::move(*maps);
  } else {
    core::logWarning("{}", core::formatMessage(messages::SoundNoMaps, maps.error().message));
  }
}

void StageSoundBank::enterMap(std::string_view mapId) {
  if (!mapsRead_) {
    readMaps();
  }
  const assets::MapEntry* map = maps_ ? maps_->find(mapId) : nullptr;
  if (map == nullptr) {
    // A map a pack added since the table was read (a map editor's new map, after reload_map).
    readMaps();
    map = maps_ ? maps_->find(mapId) : nullptr;
  }
  mapBank_.reset();
  // map.c: loadMap loads the new map's bank over whatever slot 8 held.
  battleBankKept_ = false;
  if (map != nullptr && map->soundId >= 0) {
    mapBank_ = bankFolderOf(map->soundId);
  }
}

void StageSoundBank::useScene(std::optional<std::int32_t> soundId) {
  sceneBank_.reset();
  battleBankKept_ = false;
  if (soundId) {
    sceneBank_ = bankFolderOf(*soundId);
  }
  core::logDebug("[port:sound] loadMapSounds2 (sound_async.c:233): slot 8 bank={}",
                 sceneBank_.value_or(mapBank_.value_or(std::string{})));
}

void StageSoundBank::startBattle() {
  inBattle_ = true;
  battleBankKept_ = false;
  core::logDebug("[port:sound] loadSB (sound_async.c:208): slot 8 bank={}",
                 folder().value_or("none"));
}

void StageSoundBank::endBattle(bool won) {
  inBattle_ = false;
  battleBankKept_ = !won;
  if (won) {
    sceneBank_.reset();
  }
  core::logDebug("[port:sound] {}: slot 8 bank={}",
                 won ? "BTL_handleVictorySequence (battle_main.c:893): loadMapSounds2"
                     : "BTL_deinitializeCombat (battle_main.c:766): no victory, no reload",
                 folder().value_or("none"));
}

std::optional<std::string> StageSoundBank::folder() const {
  if (inBattle_ || battleBankKept_) {
    return std::string{BattleBank};
  }
  return sceneBank_ ? sceneBank_ : mapBank_;
}

void StageSoundBank::addUsed(std::set<std::string, std::less<>>& used) const {
  for (const std::optional<std::string>& bank : {mapBank_, sceneBank_}) {
    if (bank) {
      used.insert(*bank);
    }
  }
  if (inBattle_ || battleBankKept_) {
    used.emplace(BattleBank);
  }
}

} // namespace dwe::session
