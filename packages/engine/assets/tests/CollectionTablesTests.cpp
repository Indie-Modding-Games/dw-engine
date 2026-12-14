#include <FileSystem.hpp>
#include <MedalTable.hpp>
#include <PackManifest.hpp>
#include <TableComposition.hpp>
#include <TournamentComposition.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <array>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

template <typename T>
std::string errorOf(const dwe::core::Result<T>& result) {
  return result ? std::string{} : result.error().message;
}

constexpr std::string_view BaseMedals = R"(medals:
- {id: "first_cup", index: 0, name: "First Cup", description: ["One"]}
)";

constexpr std::string_view BaseCups = R"(tournaments:
- {id: "grade_d", index: 0, name: "D Cup", grade: "D"}
schedule: []
medal_ids: []
)";

constexpr std::string_view PackMedals = R"(medals:
- id: "test_pack:veteran"
  name: "Veteran"
  description: ["Reach tamer level 2"]
  picture: "texture/test/veteran"
  award: [{kind: tamer_level, at_least: 2}]
)";

constexpr std::string_view PackCups = R"(tournaments:
- {id: "grade_d", name: "Rookie Cup", grade: "D"}
- id: "test_pack:fire_cup"
  name: "Fire Cup"
  grade: "C"
  entry: {specialties: [fire]}
  days: [1, 2]
)";

constexpr std::array<std::pair<std::string_view, std::string_view>, 6> CollectionFiles{{
    {"base/pack.yaml", "id: base\nversion: 1.0.0\nlayer: base\n"},
    {"base/data/medals.yaml", BaseMedals},
    {"base/data/tournaments.yaml", BaseCups},
    {"test_pack/pack.yaml", "id: test_pack\nversion: 1.0.0\nlayer: mods\n"},
    {"test_pack/data/medals.yaml", PackMedals},
    {"test_pack/data/tournaments.yaml", PackCups},
}};

struct CollectionPacks {
  dwe::assets::MemoryFileSystem memory;
  CollectionPacks() {
    for (const auto& [path, text] : CollectionFiles) {
      memory.addFile(std::string{path}, std::string{text});
    }
  }
};

const dwe::assets::MemoryFileSystem& collectionFiles() {
  static const CollectionPacks packs;
  return packs.memory;
}

// The made-up base medal and cup, and a pack that adds one of each and renames the base cup.
dwe::assets::VirtualFileSystem collectionsWithPack() {
  using dwe::assets::PackOrigin;
  std::vector<dwe::assets::PackLocation> locations;
  for (const auto& [root, origin] :
       {std::pair{"base", PackOrigin::Engine}, std::pair{"test_pack", PackOrigin::Mod}}) {
    locations.push_back({.fileSystem = &collectionFiles(), .root = root, .origin = origin});
  }
  auto mounted = dwe::assets::VirtualFileSystem::mount(locations);
  REQUIRE_MESSAGE(mounted.has_value(), errorOf(mounted));
  return std::move(*mounted);
}

} // namespace

TEST_CASE("a pack adds medals to data/medals, numbered by the engine and marked added") {
  const auto vfs = collectionsWithPack();
  const auto table = dwe::assets::loadMedalTable(vfs);
  REQUIRE_MESSAGE(table.has_value(), errorOf(table));
  REQUIRE(table->has_value());
  const auto& medals = (*table)->medals;
  REQUIRE(medals.size() == 2);
  CHECK_FALSE(medals[0].added);
  CHECK(medals[1].id == "test_pack:veteran");
  CHECK(medals[1].index == 1);
  CHECK(medals[1].added);
  CHECK(medals[1].picture == "texture/test/veteran");
  CHECK(medals[1].award.has_value());
}

TEST_CASE("a pack adds cups to data/tournaments and may rename a base cup in its place") {
  const auto vfs = collectionsWithPack();
  const auto id = dwe::assets::AssetId::parse("data/tournaments");
  REQUIRE(id.has_value());
  const auto composed =
      dwe::assets::readComposedTableText(vfs, *id, dwe::assets::TournamentComposition);
  REQUIRE_MESSAGE(composed.has_value(), errorOf(composed));
  CHECK(composed->engineNumbered.contains("test_pack:fire_cup"));
  CHECK_FALSE(composed->engineNumbered.contains("grade_d"));
  CHECK(composed->text.find("Rookie Cup") != std::string::npos);
  CHECK(composed->text.find("fire") != std::string::npos);
}
