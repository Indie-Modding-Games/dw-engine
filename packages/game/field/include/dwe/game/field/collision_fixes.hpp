#pragma once

#include <dwe/assets/map_document.hpp>
#include <dwe/core/error.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

// Collision fixes (apps/docs/architecture/game-variants.md, «Original bugs»): cells of the original
// maps' collision that trap a character, hide part of an exit's trigger or let one walk into a
// solid prop, listed in `field/collision_fixes` of the game pack
// (packages/content/schemas/field_collision_fixes.schema.json). Each map entry gets them on top of
// its collision, only where the cell still holds the value the fix was written for.
namespace dwe::game::field {

struct CollisionFix {
  std::string map;
  assets::CollisionCell cell;
  std::uint8_t original = 0;
  std::uint8_t fixed = 0;
  std::string reason;
};

[[nodiscard]] core::Result<std::vector<CollisionFix>> parseCollisionFixes(std::string_view yaml);

[[nodiscard]] core::Result<std::vector<CollisionFix>>
loadCollisionFixes(const assets::VirtualFileSystem& vfs);

// The fixes of `map` a collision does not hold the original value of: the data is not the
// disc's the table was written for (another disc, a mod's map).
[[nodiscard]] std::vector<const CollisionFix*>
mismatchedCollisionFixes(const assets::MapCollision& collision, std::string_view map,
                         std::span<const CollisionFix> fixes);

// Applies the fixes of `map` whose cell holds its original value; returns how many did.
std::size_t applyCollisionFixes(assets::MapCollision& collision, std::string_view map,
                                std::span<const CollisionFix> fixes);

// Applies the fixes of `map` as applyCollisionFixes does and logs a warning for each one the
// collision does not hold the original value of.
void fixMapCollision(assets::MapCollision& collision, std::string_view map,
                     std::span<const CollisionFix> fixes);

} // namespace dwe::game::field
