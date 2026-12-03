#pragma once

#include <ExtractedContentPacks.hpp>
#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/move_table.hpp>
#include <dwe/assets/virtual_file_system.hpp>

#include <doctest/doctest.h>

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
  const auto content = dwe::test_support::ExtractedContentPacks::open();
  if (!content) {
    return std::nullopt;
  }
  const dwe::assets::VirtualFileSystem& vfs = content->files();
  auto moves = dwe::assets::loadMoveTable(vfs, *dwe::assets::AssetId::parse("data/moves"));
  REQUIRE_MESSAGE(moves.has_value(), errorOf(moves));
  auto digimon = dwe::assets::loadDigimonTable(vfs, *dwe::assets::AssetId::parse("data/digimon"));
  REQUIRE_MESSAGE(digimon.has_value(), errorOf(digimon));
  return ExtractedTables{.moves = std::move(*moves), .digimon = std::move(*digimon)};
}

} // namespace battle_test
