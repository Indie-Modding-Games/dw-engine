#include <dwe/assets/digimon_table.hpp>
#include <dwe/ruleset/species_extra.hpp>

#include <doctest/doctest.h>

#include <string>
#include <utility>
#include <vector>

namespace dwe::ruleset {
namespace {

assets::DigimonTable installed() {
  assets::DigimonTable table;
  for (const char* id : {"agum", "grey", "sample:pebblemon"}) {
    assets::DigimonRow row;
    row.id = id;
    table.digimon.push_back(std::move(row));
  }
  return table;
}

// A mod's patches: one for a species the player removed, one that copies it, one that evolves to
// both an installed and a removed species, and the removed one as a Mega.
SpeciesExtra modPatches() {
  SpeciesExtra extra;
  extra.species["sample:gone"].evolvesFrom = std::vector<std::string>{"agum"};
  extra.species["sample:copycat"].movesCopy = "sample:gone";
  extra.species["agum"].evolvesTo =
      std::vector<std::string>{"grey", "sample:pebblemon", "sample:gone"};
  extra.megaStep = MegaStep{.mega = {"sample:gone", "grey"}};
  return extra;
}

TEST_CASE("a mod ruleset's rows that name a removed community species are left out") {
  SpeciesExtra extra = modPatches();
  CHECK(absentSpecies(extra, installed()) ==
        std::vector<std::string>{"sample:copycat", "sample:gone"});
  pruneAbsentSpecies(extra, installed());
  CHECK(extra.species.size() == 1);
  REQUIRE(extra.find("agum") != nullptr);
  CHECK(*extra.find("agum")->evolvesTo == std::vector<std::string>{"grey", "sample:pebblemon"});
  CHECK(extra.megaStep->mega == std::vector<std::string>{"grey"});
  CHECK(absentSpecies(extra, installed()).empty());
}

TEST_CASE("a base species the table lacks is never pruned: applying it stays an error") {
  SpeciesExtra extra;
  extra.species["koro"].level = 1;
  CHECK(absentSpecies(extra, installed()).empty());
  pruneAbsentSpecies(extra, installed());
  assets::DigimonTable table = installed();
  CHECK_FALSE(applySpeciesExtra(extra, table).has_value());
}

} // namespace
} // namespace dwe::ruleset
