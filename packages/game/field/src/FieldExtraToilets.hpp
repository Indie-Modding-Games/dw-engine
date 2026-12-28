#pragma once

#include <CoreError.hpp>
#include <CoreMath.hpp>
#include <MapDocument.hpp>
#include <MapTable.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

// Extra toilets (an engine improvement, off by default; docs/modules/apps/game.md, «Extra
// toilets»): toilet booths placed on any map from `field/extra_toilets` of the game pack
// (packages/content/schemas/field_extra_toilets.schema.json), so a mod can add its own. One entry
// gives all of it: the booth's model drawn there, its cells solid, the cells in front of it the
// toilet trigger, and the original's toilet routine (tamer.c: checkMapInteraction, partner.c:
// tickPartnerToilet): the partner that needs it runs in front of the booth and walks in. The booth
// can come in several sizes, and the one that stands is the one the partner fits in.
namespace dwe::game::field {

// The side of the ground a booth stands on when its document gives none: 200 x 200, the 2 x 2 cells
// around a cell corner when it faces a quarter turn.
inline constexpr std::int32_t ExtraToiletSide = 200;
// How far outside its front the partner stops before walking in.
inline constexpr float ExtraToiletApproach = assets::CollisionCellSize;
// How deep the strip of trigger cells in front of the booth is: two cells.
inline constexpr float ExtraToiletStrip = 2.0F * assets::CollisionCellSize;
// What its walls take of its side.
inline constexpr float ExtraToiletWalls = 10.0F;

// The room a partner takes as it is drawn, in world units: its width and height, and how far it
// reaches ahead of and behind where it stands.
struct PartnerRoom {
  float width = 0.0F;
  float height = 0.0F;
  float ahead = 0.0F;
  float behind = 0.0F;

  // The room that holds both.
  [[nodiscard]] PartnerRoom with(const PartnerRoom& other) const;
};

// One size of the booth: its model (an asset id of the packs), the side of the square it stands on
// and the height free under its roof.
struct ToiletBooth {
  std::string model;
  std::int32_t side = ExtraToiletSide;
  std::int32_t clear = 0;

  [[nodiscard]] bool holds(const PartnerRoom& partner) const;
};

// An extra toilet of a map.
struct ExtraToilet {
  std::string map;
  // The booth's middle on the original's axes (x, z), like the toilet points (TOILET_DATA).
  glm::ivec2 position{0};
  // The original Y rotation (0-4095) the booth's open front faces.
  std::int32_t facing = 0;
  // The booth that stands there.
  ToiletBooth booth;
  // The bigger booths it can grow to, each bigger than the one before, and the middle of the last
  // one: it grows toward that place, so that it does not cut what is behind it.
  std::vector<ToiletBooth> larger = {};
  std::optional<glm::ivec2> largestPosition = std::nullopt;
  // How far in front of the middle the partner stands in it.
  float standing = 0.0F;

  // This toilet with the smallest booth that holds the partner, else the largest it has.
  [[nodiscard]] ExtraToilet fitted(const PartnerRoom& partner) const;
  // Whether something this near (in world units) to its ground stands at a world point.
  [[nodiscard]] bool covers(const glm::vec3& point, float near) const;

  // Where the booth stands in world space, and its yaw: the model's +Z is its front.
  [[nodiscard]] glm::vec3 worldPosition() const;
  [[nodiscard]] float yaw() const;
  // The toilet's two points (MapToilet's index stays 0): ExtraToiletApproach before its front, then
  // where the partner stands in it.
  [[nodiscard]] assets::MapToilet points() const;
  // The cells under the booth (their middles inside it), which it makes solid.
  [[nodiscard]] std::vector<assets::CollisionCell> footprint() const;
  // The cells of the strip in front of it, as wide as the booth and ExtraToiletStrip deep, which
  // take the toilet trigger.
  [[nodiscard]] std::vector<assets::CollisionCell> frontCells() const;
};

// Parses the text of `field/extra_toilets`. Unknown and missing keys are errors.
[[nodiscard]] core::Result<std::vector<ExtraToilet>> parseExtraToilets(std::string_view yaml);

// Reads `field/extra_toilets` from the virtual file system.
[[nodiscard]] core::Result<std::vector<ExtraToilet>>
loadExtraToilets(const assets::VirtualFileSystem& vfs);

} // namespace dwe::game::field
