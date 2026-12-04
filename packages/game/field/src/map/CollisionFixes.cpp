#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/assets/yaml_reader.hpp>
#include <dwe/core/log.hpp>
#include <dwe/core/yaml.hpp>
#include <dwe/game/field/collision_fixes.hpp>

#include <format>
#include <utility>

namespace dwe::game::field {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view CollisionFixesId = "field/collision_fixes";
constexpr std::string_view Context = "collision fixes";

CollisionFix readFix(YamlReader& reader, const YamlNode& node) {
  CollisionFix fix;
  if (!reader.expectKeys(node, "a collision fix", {"map", "cell", "original", "fixed", "reason"})) {
    return fix;
  }
  fix.map = reader.text(reader.field(node, "map"));
  const YamlNode& cellNode = reader.field(node, "cell");
  const auto cell = reader.sequence(cellNode, "cell", 2);
  if (cell.size() == 2) {
    fix.cell = {.column = reader.integer<std::int32_t>(cell[0]),
                .row = reader.integer<std::int32_t>(cell[1])};
    if (!assets::MapCollision::contains(fix.cell)) {
      reader.fail(cellNode, "cell is outside the 100 x 100 grid");
    }
  }
  fix.original = reader.integer<std::uint8_t>(reader.field(node, "original"));
  fix.fixed = reader.integer<std::uint8_t>(reader.field(node, "fixed"));
  fix.reason = reader.text(reader.field(node, "reason"));
  return fix;
}

bool holdsOriginal(const assets::MapCollision& collision, const CollisionFix& fix) {
  return collision.value(fix.cell) == fix.original;
}

} // namespace

core::Result<std::vector<CollisionFix>> parseCollisionFixes(std::string_view yaml) {
  auto tree = core::parseYaml(yaml);
  if (!tree) {
    return std::unexpected{core::Error{std::format("{}: {}", Context, tree.error().message)}};
  }
  YamlReader reader;
  std::vector<CollisionFix> fixes;
  if (reader.expectKeys(*tree, Context, {"fixes"})) {
    for (const YamlNode& node : reader.sequence(reader.field(*tree, "fixes"), "fixes")) {
      fixes.push_back(readFix(reader, node));
    }
  }
  return reader.finish(std::move(fixes), Context);
}

core::Result<std::vector<CollisionFix>> loadCollisionFixes(const assets::VirtualFileSystem& vfs) {
  auto id = assets::AssetId::parse(CollisionFixesId);
  if (!id) {
    return std::unexpected{id.error()};
  }
  auto bytes = vfs.read(*id);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  return parseCollisionFixes(
      std::string_view{reinterpret_cast<const char*>(bytes->data()), bytes->size()});
}

std::vector<const CollisionFix*> mismatchedCollisionFixes(const assets::MapCollision& collision,
                                                          std::string_view map,
                                                          std::span<const CollisionFix> fixes) {
  std::vector<const CollisionFix*> mismatched;
  for (const CollisionFix& fix : fixes) {
    if (fix.map == map && !holdsOriginal(collision, fix)) {
      mismatched.push_back(&fix);
    }
  }
  return mismatched;
}

std::size_t applyCollisionFixes(assets::MapCollision& collision, std::string_view map,
                                std::span<const CollisionFix> fixes) {
  std::size_t applied = 0;
  for (const CollisionFix& fix : fixes) {
    if (fix.map == map && holdsOriginal(collision, fix)) {
      collision.setValue(fix.cell, fix.fixed);
      ++applied;
    }
  }
  return applied;
}

void fixMapCollision(assets::MapCollision& collision, std::string_view map,
                     std::span<const CollisionFix> fixes) {
  for (const CollisionFix* skipped : mismatchedCollisionFixes(collision, map, fixes)) {
    core::logWarning("field: collision fix ({}, {}) on {} skipped: the cell holds {}, not {}",
                     skipped->cell.column, skipped->cell.row, map, collision.value(skipped->cell),
                     skipped->original);
  }
  applyCollisionFixes(collision, map, fixes);
}

} // namespace dwe::game::field
