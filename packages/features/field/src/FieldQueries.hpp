#pragma once

#include <AssetsImage.hpp>
#include <MapDocument.hpp>
#include <MapTable.hpp>
#include <SceneWorld.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::features::field {

// How long the last map change took, in milliseconds: reading the map through the VFS, entering it
// in the field and handing it to the map renderer (its uploads happen in the next frame).
struct MapChangeTiming {
  std::string from;
  std::string to;
  double loadMilliseconds = 0.0;
  double totalMilliseconds = 0.0;
};

// How the map on screen was entered: the exit (none when entered at a place, as a loaded game is)
// and the collision value of the map change that led there (0 when none did).
struct MapArrival {
  std::optional<std::int32_t> exit;
  std::int32_t trigger = 0;
  // The arrival section of the script's warp the field took here (MapChange::arrivalSection).
  std::optional<std::int32_t> section = std::nullopt;
};

// What the other features read of the field: the map shown, how it was entered and the world its
// characters live in.
class FieldQueries {
public:
  FieldQueries() = default;
  FieldQueries(const FieldQueries&) = delete;
  FieldQueries& operator=(const FieldQueries&) = delete;
  FieldQueries(FieldQueries&&) = delete;
  FieldQueries& operator=(FieldQueries&&) = delete;
  virtual ~FieldQueries();

  [[nodiscard]] virtual const scene::World& world() const = 0;
  [[nodiscard]] virtual const assets::MapDocument& map() const = 0;
  // The map's picture by day, small and opaque; empty when it has none.
  [[nodiscard]] virtual const assets::Image& smallPicture() const = 0;
  // The key of the current map's name among the texts (nameKeyOf), empty when it has none.
  [[nodiscard]] virtual const std::string& mapNameKey() const = 0;
  // The key of a map's name among the texts (mapNameKeyOf with the map table).
  [[nodiscard]] virtual std::string nameKeyOf(std::string_view mapId) const = 0;
  // Grows by one on every map entered, so the app notices a change (minimap, autotests).
  [[nodiscard]] virtual std::uint32_t mapSerial() const = 0;
  [[nodiscard]] virtual const MapArrival& mapArrival() const = 0;
  [[nodiscard]] virtual const std::optional<MapChangeTiming>& lastMapChange() const = 0;
  // field/map_table, or none when the pack has none.
  [[nodiscard]] virtual const assets::MapTable* mapTable() const = 0;
};

} // namespace dwe::features::field
