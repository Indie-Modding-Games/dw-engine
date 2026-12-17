#include <DigimonTable.hpp>
#include <SpeciesCatalog.hpp>
#include <SpeciesEdges.hpp>

#include <doctest/doctest.h>

#include <algorithm>

#include "SpeciesMount.hpp"

namespace dwe::species {

namespace {

using test_support::TempFolder;

constexpr std::string_view CatalogFromBase = R"(from:
  - species: species_a
    requires: { stats: { defense: 150 }, care_mistakes: { max: 3 }, weight: 25 }
to:
  - species: gone.away
)";

assets::EvolutionTable baseEvolution() {
  assets::EvolutionTable table;
  table.paths.push_back({.digimon = "species_a", .index = 0});
  table.paths.back().to.at(0) = "species_b";
  table.paths.push_back({.digimon = "species_b", .index = 1});
  table.paths.back().from.at(0) = "species_a";
  return table;
}

} // namespace

TEST_CASE(
    "the catalog adds an installed species after its source's targets and prunes edges to missing ones") {
  const TempFolder folder;
  test::writeSpecies(folder, "sample.pebble", CatalogFromBase);
  const test::SpeciesMount mount{folder};
  REQUIRE_MESSAGE(mount.files, mount.error);
  const auto catalog = SpeciesCatalog::read(*mount.files);
  REQUIRE_MESSAGE(catalog, catalog.error().message);
  for (const CatalogNote& note : catalog->notes()) {
    MESSAGE(note.what, ": ", note.why);
  }
  REQUIRE(catalog->species().size() == 1);
  CHECK(catalog->find("sample:pebble") == SpeciesHandle{0});
  CHECK(catalog->at(SpeciesHandle{0}).pack == "sample");
  CHECK(catalog->hash().size() == 40);

  const auto digimon =
      assets::loadDigimonTable(*mount.files, *assets::AssetId::parse("data/digimon"));
  REQUIRE(digimon);
  assets::EvolutionTable table = baseEvolution();
  const std::vector<CatalogNote> pruned = applyEdges(*catalog, *digimon, table);
  CHECK(table.paths[0].to.at(0) == "species_b");
  CHECK(table.paths[0].to.at(1) == "sample:pebble");
  const auto own = std::ranges::find(table.paths, std::optional<std::string>{"sample:pebble"},
                                     &assets::EvolutionPathEntry::digimon);
  REQUIRE(own != table.paths.end());
  CHECK(own->from.at(0) == "species_a");
  REQUIRE(table.requirements.size() == 1);
  CHECK(table.requirements[0].target == "sample:pebble");
  CHECK(table.requirements[0].defense == 150);
  CHECK(table.requirements[0].hp == -1);
  CHECK(table.requirements[0].flags == 0x10);
  REQUIRE(table.statsGains.size() == 1);
  CHECK(table.statsGains[0].hp == 1200);
  REQUIRE(pruned.size() == 1);
  CHECK(pruned[0].kind == CatalogNoteKind::Pruned);
  CHECK(pruned[0].what == "sample:pebble -> gone:away");
  CHECK(pruned[0].why == "gone:away is not installed");
}

TEST_CASE("the installed species' definitions are found by the folder of their model") {
  const TempFolder folder;
  test::writeSpecies(folder, "sample.pebble", {}, "chibi: false\n");
  test::writeSpecies(folder, "sample.stone");
  const test::SpeciesMount mount{folder};
  REQUIRE_MESSAGE(mount.files, mount.error);
  const auto installed = installedDefinitions(*mount.files);
  REQUIRE(installed.size() == 2);
  REQUIRE(installed.contains("sample/pebble"));
  CHECK(installed.at("sample/pebble").id.str() == "sample.pebble");
  CHECK_FALSE(installed.at("sample/pebble").chibi);
  CHECK(installed.at("sample/stone").chibi);
}

TEST_CASE("an edge two species declare differently is the later one's, with a conflict note") {
  const TempFolder folder;
  test::writeSpecies(folder, "sample.pebble", "to:\n  - species: other.leaf\n    priority: 1\n");
  test::writeSpecies(folder, "other.leaf", "from:\n  - species: sample.pebble\n    priority: 9\n");
  folder.write("load_order.yaml", "format: 1\nenabled: [sample.pebble, other.leaf]\n");
  const test::SpeciesMount mount{folder};
  REQUIRE_MESSAGE(mount.files, mount.error);
  const auto catalog = SpeciesCatalog::read(*mount.files);
  REQUIRE(catalog);
  REQUIRE(catalog->edges().size() == 1);
  CHECK(catalog->edges()[0].priority == 9);
  REQUIRE(catalog->notes().size() == 1);
  CHECK(catalog->notes()[0].kind == CatalogNoteKind::Conflict);
  CHECK(catalog->notes()[0].why.find("other.leaf loads later") != std::string::npos);
}

TEST_CASE("an empty catalog leaves the evolution table as it was") {
  const TempFolder folder;
  const test::SpeciesMount mount{folder};
  REQUIRE_MESSAGE(mount.files, mount.error);
  const auto catalog = SpeciesCatalog::read(*mount.files);
  REQUIRE(catalog);
  CHECK(catalog->species().empty());
  const auto digimon =
      assets::loadDigimonTable(*mount.files, *assets::AssetId::parse("data/digimon"));
  REQUIRE(digimon);
  assets::EvolutionTable table = baseEvolution();
  CHECK(applyEdges(*catalog, *digimon, table).empty());
  CHECK(table.paths.size() == 2);
}

} // namespace dwe::species
