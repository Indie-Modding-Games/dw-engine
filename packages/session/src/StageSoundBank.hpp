#pragma once

#include <MapTable.hpp>
#include <VirtualFileSystem.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <string_view>

namespace dwe::session {

// The bank of slot 8: the map's, sound/esall/<sound_id of data/maps>, a scene's in its place, or
// the battle bank while a battle (or a fled or lost one) holds the slot.
class StageSoundBank {
public:
  explicit StageSoundBank(const assets::VirtualFileSystem* files);

  void enterMap(std::string_view mapId);
  void useScene(std::optional<std::int32_t> soundId);
  void startBattle();
  void endBattle(bool won);
  [[nodiscard]] std::optional<std::string> folder() const;
  void addUsed(std::set<std::string, std::less<>>& used) const;

private:
  // Reads the map table (again), for the banks of the maps.
  void readMaps();

  const assets::VirtualFileSystem* files_;
  std::optional<assets::MapTable> maps_;
  bool mapsRead_ = false;
  std::optional<std::string> mapBank_;
  std::optional<std::string> sceneBank_;
  bool inBattle_ = false;
  // A fled or lost battle's bank, still in slot 8.
  bool battleBankKept_ = false;
};

} // namespace dwe::session
