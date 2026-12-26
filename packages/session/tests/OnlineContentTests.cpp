#include <DigimonTable.hpp>
#include <FileSystem.hpp>
#include <OnlineContent.hpp>
#include <Ruleset.hpp>
#include <SpeciesPacks.hpp>
#include <TempFolder.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "DigimonRows.hpp"
#include "session_fixture.hpp"

namespace {

using dwe::assets::VirtualFileSystem;
using dwe::session::OnlineContent;
using dwe::session::testing::digimonYamlRow;
using dwe::session::testing::errorOf;

constexpr std::string_view Pebblemon = "sample:pebblemon";
constexpr int AgumHeight = 200;

// A copy of the sample species, to change one of its files.
class SpeciesCopy {
public:
  SpeciesCopy() {
    std::filesystem::copy(std::filesystem::path{DWE_SPECIES_EXAMPLES} / "sample.pebblemon", at(),
                          std::filesystem::copy_options::recursive);
  }

  void change(std::string_view file, std::string_view from, std::string_view to) const {
    std::ifstream in{at() / file, std::ios::binary};
    std::string text{std::istreambuf_iterator<char>{in}, {}};
    const std::size_t place = text.find(from);
    REQUIRE(place != std::string::npos);
    text.replace(place, from.size(), to);
    std::ofstream{at() / file, std::ios::binary} << text;
  }

  [[nodiscard]] const std::filesystem::path& folder() const { return folder_.path(); }

private:
  [[nodiscard]] std::filesystem::path at() const { return folder_.path() / "sample.pebblemon"; }

  dwe::test_support::TempFolder folder_;
};

// A player's game: made-up base tables, the game pack, and the species of a folder.
class Game {
public:
  explicit Game(const std::filesystem::path& species = {}, int agumHeight = AgumHeight) {
    memory_.addFile("base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\n");
    for (const std::string_view role : dwe::session::testing::OriginalTables) {
      memory_.addFile(std::format("base/data/{}.yaml", role), std::format("{}: []\n", role));
    }
    std::string agum = digimonYamlRow("agum", 0, 3);
    agum.replace(agum.find("height: 200"), std::string_view{"height: 200"}.size(),
                 std::format("height: {}", agumHeight));
    memory_.addFile("base/data/digimon.yaml", "digimon:\n" + agum + digimonYamlRow("grey", 1, 4));
    memory_.addFile("base/data/evolution.yaml", "requirements: []\nstats_gains: []\npaths: []\n");
    std::vector<dwe::assets::PackLocation> packs{{.fileSystem = &memory_,
                                                  .root = "base",
                                                  .fillsGaps = false,
                                                  .origin = dwe::assets::PackOrigin::Engine},
                                                 {.fileSystem = &disk_,
                                                  .root = DWE_GAME_PACK,
                                                  .fillsGaps = false,
                                                  .origin = dwe::assets::PackOrigin::Engine}};
    if (!species.empty()) {
      species_ = std::make_unique<dwe::species::SpeciesPacks>(species);
      for (const std::filesystem::path& root : species_->packRoots()) {
        packs.push_back({.fileSystem = &species_->files(), .root = root});
      }
    }
    auto files = VirtualFileSystem::mount(packs);
    REQUIRE_MESSAGE(files, errorOf(files));
    files_ = std::make_unique<VirtualFileSystem>(std::move(*files));
  }

  [[nodiscard]] const VirtualFileSystem& files() const { return *files_; }

  [[nodiscard]] OnlineContent content() const {
    auto rules = dwe::ruleset::loadRuleset(*files_, dwe::ruleset::OriginalRuleset);
    REQUIRE_MESSAGE(rules, errorOf(rules));
    auto content = dwe::session::onlineContentOf(*rules, *files_);
    REQUIRE_MESSAGE(content, errorOf(content));
    return std::move(*content);
  }

private:
  dwe::assets::MemoryFileSystem memory_;
  dwe::assets::DiskFileSystem disk_;
  std::unique_ptr<dwe::species::SpeciesPacks> species_;
  std::unique_ptr<VirtualFileSystem> files_;
};

std::string printOf(const SpeciesCopy& copy) {
  const OnlineContent content = Game{copy.folder()}.content();
  REQUIRE(content.species.contains(Pebblemon));
  return content.species.find(Pebblemon)->second.print;
}

} // namespace

TEST_CASE("installed species stay out of the hash that two players compare") {
  const SpeciesCopy copy;
  const OnlineContent without = Game{}.content();
  const OnlineContent with = Game{copy.folder()}.content();
  CHECK(without.hash.size() == 40);
  CHECK(with.hash == without.hash);
  CHECK(without.species.empty());
  REQUIRE(with.species.size() == 1);
  CHECK(with.species.begin()->first == Pebblemon);
  CHECK(with.species.begin()->second.level == 4);
  CHECK_FALSE(with.species.begin()->second.name.empty());
  CHECK(dwe::session::installedSpecies(Game{copy.folder()}.files()) ==
        std::vector{std::string{Pebblemon}});
}

TEST_CASE("another base row is another hash, with the same species installed") {
  const SpeciesCopy copy;
  const OnlineContent one = Game{copy.folder()}.content();
  const OnlineContent other = Game{copy.folder(), AgumHeight + 1}.content();
  CHECK(one.hash != other.hash);
  CHECK(one.species == other.species);
}

TEST_CASE("a species' print follows what a battle reads of it, not its texts") {
  const std::string print = printOf(SpeciesCopy{});
  CHECK(printOf(SpeciesCopy{}) == print);
  const SpeciesCopy wider;
  wider.change("species.yaml", "radius: 90", "radius: 95");
  CHECK(printOf(wider) != print);
  // What it gains on evolving travels with the partner.
  const SpeciesCopy stronger;
  stronger.change("species.yaml", "offense: 110", "offense: 999");
  CHECK(printOf(stronger) == print);
  const SpeciesCopy renamed;
  renamed.change("text/es.yaml", "ebblemon", "iedramon");
  CHECK(printOf(renamed) == print);
}

TEST_CASE("the stand-in of a missing species is the first original one of its stage") {
  dwe::assets::DigimonRow installed = dwe::session::testing::madeUpRow("sample:first", 1, {});
  dwe::assets::DigimonRow drawn = dwe::session::testing::madeUpRow("drawn", 7, {});
  dwe::assets::DigimonRow later = dwe::session::testing::madeUpRow("later", 9, {});
  dwe::assets::DigimonRow noModel = dwe::session::testing::madeUpRow("no_model", 2, {});
  for (dwe::assets::DigimonRow* row : {&installed, &drawn, &later}) {
    row->boneCount = 10;
  }
  const dwe::assets::DigimonTable table{{later, installed, noModel, drawn}};
  const dwe::net::ContentPrints prints{{"sample:first", {.print = "p", .name = "F", .level = 3}}};
  CHECK(dwe::session::standInSpecies(table, prints, 3) == "drawn");
  // Nobody of that stage: the nearest one below.
  CHECK(dwe::session::standInSpecies(table, prints, 6) == "drawn");
  CHECK_FALSE(dwe::session::standInSpecies(table, prints, 2));
}
