#pragma once

#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/file_system.hpp>
#include <dwe/assets/move_table.hpp>
#include <dwe/assets/pak.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/test_support/user_assets.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <optional>
#include <utility>

#include "../fixture.hpp"

namespace battle_test {

struct ExtractedTables {
  dwe::assets::MoveTable moves;
  dwe::assets::DigimonTable digimon;
};

// The moves and Digimon tables extracted from the user's disc, or nothing when DWE_CONTENT is not
// set.
inline std::optional<ExtractedTables> extractedTables() {
  const std::optional<std::filesystem::path> mountedContent = dwe::test_support::userContent();
  if (!mountedContent) {
    MESSAGE("DWE_CONTENT is not set: skipping the test on extracted content");
    return std::nullopt;
  }
  const std::filesystem::path& content = *mountedContent;
  const dwe::assets::DiskFileSystem disk;
  const auto found = dwe::assets::findPacks(disk, content);
  REQUIRE_MESSAGE(found.has_value(), errorOf(found));
  const auto opened = dwe::assets::openPacks(disk, found->packs, dwe::assets::PackOrigin::Engine);
  REQUIRE_MESSAGE(opened.has_value(), errorOf(opened));
  const auto vfs = dwe::assets::VirtualFileSystem::mount(opened->locations);
  REQUIRE_MESSAGE(vfs.has_value(), errorOf(vfs));
  auto moves = dwe::assets::loadMoveTable(*vfs, *dwe::assets::AssetId::parse("data/moves"));
  REQUIRE_MESSAGE(moves.has_value(), errorOf(moves));
  auto digimon = dwe::assets::loadDigimonTable(*vfs, *dwe::assets::AssetId::parse("data/digimon"));
  REQUIRE_MESSAGE(digimon.has_value(), errorOf(digimon));
  return ExtractedTables{.moves = std::move(*moves), .digimon = std::move(*digimon)};
}

} // namespace battle_test
