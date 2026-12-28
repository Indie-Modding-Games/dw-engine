#pragma once

#include <FieldBodies.hpp>
#include <FieldCollisionFixes.hpp>
#include <FieldExtraToilets.hpp>
#include <MapDocument.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <vector>

namespace dwe::game::field {

// Extra toilets (extra_toilets.hpp, an engine improvement, off by default): the list of every
// map's, and whether they are on. While on, the free cells under the current map's booths are
// solid and those in front of them take the toilet trigger (set on each map entry); turned off,
// they are free again.
class ExtraToiletPlaces {
public:
  ExtraToiletPlaces(const FieldBodies& bodies, assets::MapCollision& collision,
                    const std::string& mapId)
      : bodies_(&bodies), collision_(&collision), mapId_(&mapId) {}

  void set(std::vector<ExtraToilet> toilets);
  void setOn(bool on);
  [[nodiscard]] bool on() const { return on_; }
  // Gives each booth of the current map the size the partner fits in (ExtraToilet::fitted), once
  // nobody of `standing` is where the new one goes; until then the old one stays. Whether any
  // changed.
  bool fit(const PartnerRoom& partner, std::span<const glm::vec3> standing);
  // The extra toilet of the current map whose trigger the cell holds, if any.
  [[nodiscard]] const ExtraToilet* at(assets::CollisionCell cell) const;
  // The extra toilets of the current map while they are on, to draw; none while off.
  [[nodiscard]] std::vector<const ExtraToilet*> here() const;
  // Places the current map's booths on a collision just put in place.
  void placeOnNew();

private:
  struct Cell {
    assets::CollisionCell cell;
    std::size_t toilet = 0;
    bool trigger = false;
  };

  void place();
  void clear();
  void fitAll();

  const FieldBodies* bodies_;
  assets::MapCollision* collision_;
  const std::string* mapId_;
  // As the document gives them, and as they stand.
  std::vector<ExtraToilet> toilets_;
  std::vector<ExtraToilet> fitted_;
  PartnerRoom partner_;
  bool on_ = false;
  std::vector<Cell> cells_;
};

// The cells under what stands on the map and moves (figures.hpp): blocked while it is there, and
// what they were before once it leaves.
class SolidCells {
public:
  explicit SolidCells(assets::MapCollision& collision) : collision_(&collision) {}

  // Blocks these cells in place of the ones before.
  void set(std::vector<assets::CollisionCell> cells);
  // Forgets them without touching the collision, which another took the place of.
  void forget() { cells_.clear(); }
  // Changes the collision as if nothing stood on it.
  template <typename Change>
  void around(Change change) {
    lift();
    change();
    block();
  }
  // The value a cell has with nothing on it, and whether that is a wall.
  [[nodiscard]] std::uint8_t valueAt(assets::CollisionCell cell) const;
  [[nodiscard]] bool wallAt(assets::CollisionCell cell) const {
    return (valueAt(cell) & assets::MapCollision::BlockedBit) != 0;
  }

private:
  struct Cell {
    assets::CollisionCell cell;
    std::uint8_t beneath = 0;
  };

  void lift();
  void block();

  assets::MapCollision* collision_;
  std::vector<Cell> cells_;
};

// The map the field is on: its id, its collision grid as the scripts change it, its regions and its
// exits.
class FieldTerrain {
public:
  FieldTerrain(const FieldBodies& bodies, std::function<void()> replaced)
      : toilets_(bodies, collision_, mapId_), solid_(collision_), replaced_(std::move(replaced)) {}

  void enter(const assets::MapDocument& map);
  // The id of the current map; empty before the first enterMap.
  [[nodiscard]] const std::string& mapId() const { return mapId_; }
  // The current map's collision grid, for the minimap.
  [[nodiscard]] const assets::MapCollision& collision() const { return collision_; }
  // The current map's region lists, which say how the partner feels about the map.
  [[nodiscard]] const assets::MapRegions& regions() const { return regions_; }
  [[nodiscard]] const std::vector<assets::MapWarp>& warps() const { return warps_; }
  // Makes a rectangle of the current map's cells stop movement until a map is entered again, as a
  // script closes an area (map_collision.c: setImpassableRect); cells outside the grid are left
  // alone.
  void blockCells(assets::CollisionCell from, std::int32_t width, std::int32_t height);
  // Gives cells back the values the map entered with, its fixes applied.
  void openCells(assets::CollisionCell from, std::int32_t width, std::int32_t height);
  // Puts another collision grid in place of the current map's without entering it again (a map
  // editor's preview of its collision). The cells blockCells closed open again until the next map
  // entry; a trigger under the player fires only once stepped onto again (`replaced`).
  void setCollision(const assets::MapCollision& collision);
  // The collision fixes of every map (collision_fixes.hpp), applied on each map entry and to a
  // collision setCollision puts in place.
  void setCollisionFixes(std::vector<CollisionFix> fixes);
  // The cells under the map's figures.
  [[nodiscard]] auto& solid(this auto& self) { return self.solid_; }
  [[nodiscard]] auto& toilets(this auto& self) { return self.toilets_; }

private:
  std::string mapId_;
  assets::MapCollision collision_;
  // The grid the map entered with, its fixes applied, and every map's fixes.
  struct {
    assets::MapCollision collision;
    std::vector<CollisionFix> fixes;
  } entered_;
  assets::MapRegions regions_;
  std::vector<assets::MapWarp> warps_;
  ExtraToiletPlaces toilets_;
  SolidCells solid_;
  std::function<void()> replaced_;
};

} // namespace dwe::game::field
