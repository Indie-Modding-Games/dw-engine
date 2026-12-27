#pragma once

#include <FieldQueries.hpp>
#include <MapDocument.hpp>
#include <MapTable.hpp>
#include <SceneWorld.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::features::field {

// A field for the other features' tests: the map, the names and the arrival they set, no scene.
class FakeFieldQueries final : public FieldQueries {
public:
  [[nodiscard]] const scene::World& world() const override { return world_; }
  [[nodiscard]] const assets::MapDocument& map() const override { return map_; }
  [[nodiscard]] const assets::Image& smallPicture() const override {
    static const assets::Image None;
    return None;
  }
  [[nodiscard]] const std::string& mapNameKey() const override { return mapNameKey_; }
  [[nodiscard]] std::string nameKeyOf(std::string_view mapId) const override {
    const auto name = nameKeys_.find(mapId);
    return name == nameKeys_.end() ? std::string{} : name->second;
  }
  [[nodiscard]] std::uint32_t mapSerial() const override { return mapSerial_; }
  [[nodiscard]] const MapArrival& mapArrival() const override { return arrival_; }
  [[nodiscard]] const std::optional<MapChangeTiming>& lastMapChange() const override {
    return lastChange_;
  }
  // No map table: nameKeyOf answers from the names nameMap gave.
  [[nodiscard]] const assets::MapTable* mapTable() const override { return nullptr; }

  // Shows `map` as entered by `arrival`, named `nameKey`, the way a map change does.
  void enter(assets::MapDocument map, std::string nameKey, MapArrival arrival = {}) {
    map_ = std::move(map);
    mapNameKey_ = std::move(nameKey);
    arrival_ = arrival;
    ++mapSerial_;
  }
  void nameMap(const std::string& mapId, std::string nameKey) {
    nameKeys_[mapId] = std::move(nameKey);
  }
  void setLastMapChange(std::optional<MapChangeTiming> change) { lastChange_ = std::move(change); }
  [[nodiscard]] scene::World& world() { return world_; }

private:
  scene::World world_;
  assets::MapDocument map_;
  std::string mapNameKey_;
  std::map<std::string, std::string, std::less<>> nameKeys_;
  std::uint32_t mapSerial_ = 0;
  MapArrival arrival_;
  std::optional<MapChangeTiming> lastChange_;
};

} // namespace dwe::features::field
