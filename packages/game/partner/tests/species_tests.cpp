#include <AssetsPak.hpp>
#include <DigimonTable.hpp>
#include <FileSystem.hpp>
#include <Partner.hpp>
#include <PartnerRules.hpp>
#include <PartnerSpecies.hpp>
#include <RaiseTable.hpp>
#include <Ruleset.hpp>
#include <TestSupportUserAssets.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "partner_fixture.hpp"

namespace dwe::game::partner {

namespace {

// Made-up rows in the shape of the extracted tables.
std::string digimonRow(std::string_view id, std::int32_t level) {
  std::string moves;
  for (int move = 0; move < 16; ++move) {
    moves += "  - null\n";
  }
  return std::format(
      "- id: \"{}\"\n  index: 1\n  name: \"{}\"\n  file_name: \"X\"\n  bone_count: 1\n  radius: 1\n"
      "  height: 1\n  type: 0\n  level: {}\n  special:\n  - 0\n  - null\n  - null\n"
      "  drop_item: null\n  drop_chance: 0\n  moves:\n{}",
      id, id, level, moves);
}

std::string raiseRow(std::string_view digimon, std::int32_t sleepCycle) {
  return std::format(
      "- digimon: {}\n  index: 1\n  hunger_times: [7, 12, 18, -1, -1, -1, -1, -1]\n"
      "  energy_cap: 40\n  energy_threshold: 10\n  energy_usage: 2\n  poop_timer: 12\n"
      "  unknown_0e: 0\n  poop_size: 6\n  favorite_food: \"fish\"\n  sleep_cycle: {}\n"
      "  favored_region: 1\n  training_type: 2\n  default_weight: 15\n"
      "  view: {{ x: 0, y: 0, z: 0 }}\n",
      digimon, sleepCycle);
}

// The species table of these digimon and raise rows.
SpeciesTable speciesTableOf(const std::string& digimonRows, const std::string& raiseRows) {
  const auto digimon = assets::parseDigimonTable("digimon:\n" + digimonRows);
  REQUIRE_MESSAGE(digimon.has_value(), testing::errorOf(digimon));
  const auto raise = assets::parseRaiseTable("raise:\n" + raiseRows);
  REQUIRE_MESSAGE(raise.has_value(), testing::errorOf(raise));
  auto table = buildSpeciesTable(*digimon, *raise);
  REQUIRE_MESSAGE(table.has_value(), testing::errorOf(table));
  return std::move(*table);
}

} // namespace

TEST_CASE("the species table joins the raise rows with the level of their digimon") {
  const SpeciesTable table = speciesTableOf(digimonRow("hero", 0) + digimonRow("tama", 3),
                                            raiseRow("null", 0) + raiseRow("\"tama\"", 2));
  // A row with no digimon is skipped.
  CHECK(table.species().size() == 1);
  const SpeciesCare* tama = table.find("tama");
  REQUIRE(tama != nullptr);
  CHECK(tama->level == Level::Rookie);
  CHECK(tama->hungerHours[1] == 12);
  CHECK(tama->energyCap == 40);
  CHECK(tama->poopInterval == 12);
  CHECK(tama->favoriteFood == "fish");
  CHECK(tama->sleepPattern == 2);
  CHECK(tama->trainingAptitude == 2);
  CHECK(tama->defaultWeight == 15);
}

TEST_CASE("a raise row's free makes a care-free species; without it the species has needs") {
  const SpeciesTable table =
      speciesTableOf(digimonRow("calm", 3) + digimonRow("tama", 3),
                     raiseRow("\"calm\"", 2) + "  free: true\n" + raiseRow("\"tama\"", 2));
  REQUIRE(table.find("calm") != nullptr);
  REQUIRE(table.find("tama") != nullptr);
  CHECK(table.find("calm")->careFree);
  CHECK_FALSE(table.find("tama")->careFree);
}

TEST_CASE("a community species of level 6 is a Mega, a grown-up; past it the level is none") {
  const SpeciesTable table = speciesTableOf(digimonRow("summit", 6) + digimonRow("beyond", 7),
                                            raiseRow("\"summit\"", 2) + raiseRow("\"beyond\"", 2));
  REQUIRE(table.find("summit") != nullptr);
  CHECK(table.find("summit")->level == Level::Mega);
  CHECK(table.find("summit")->level > Level::Rookie);
  REQUIRE(table.find("beyond") != nullptr);
  CHECK(table.find("beyond")->level == Level::None);
}

TEST_CASE("a species with a model and no raise row borrows its stand-in's care") {
  // The developer's evolve makes an enemy's form the partner: it cares as the rookie it stands in
  // for, with its own id and level, and only its own rows count as the table's species.
  const SpeciesTable table =
      speciesTableOf(digimonRow("tama", 3) + digimonRow("enemy", 4), raiseRow("\"tama\"", 2));
  CHECK(table.species().size() == 1);
  const SpeciesCare* enemy = table.find("enemy");
  REQUIRE(enemy != nullptr);
  CHECK(enemy->id == "enemy");
  CHECK(enemy->level == Level::Champion);
  CHECK(enemy->sleepPattern == 2);
  CHECK(enemy->favoriteFood == "fish");
  CHECK(table.find("nobody") == nullptr);
}

TEST_CASE("a raise row for a digimon that is not in the table is an error") {
  const auto digimon = assets::parseDigimonTable("digimon:\n" + digimonRow("tama", 3));
  REQUIRE(digimon.has_value());
  const auto raise = assets::parseRaiseTable("raise:\n" + raiseRow("\"ghost\"", 0));
  REQUIRE(raise.has_value());
  CHECK_FALSE(buildSpeciesTable(*digimon, *raise).has_value());
}

TEST_CASE("a raise row with a missing or unknown key is an error") {
  CHECK_FALSE(assets::parseRaiseTable("raise:\n- digimon: null\n").has_value());
  CHECK_FALSE(
      assets::parseRaiseTable("raise:\n" + raiseRow("null", 0) + "  extra: 1\n").has_value());
  CHECK_FALSE(assets::parseDigimonTable("digimon:\n- id: \"tama\"\n").has_value());
}

TEST_CASE("a species whose sleep pattern is not in the rules is refused") {
  testing::OriginalRuleset original;
  const PartnerRules rules = original.rules();
  SpeciesTable table;
  SpeciesCare broken = testing::rookieSpecies("broken");
  broken.sleepPattern = 99;
  table.add(broken);
  Partner partner(rules, table, 1);
  const ruleset::GameClock clock(ruleset::ClockRules{});
  CHECK_FALSE(partner.lineage().start("broken", testing::testStats(), clock).has_value());
  CHECK_FALSE(partner.lineage().start("nobody", testing::testStats(), clock).has_value());
}

TEST_CASE(
    "the user's disc, extracted: every partner species loads and each rookie can be raised for a day") {
  const std::optional<std::filesystem::path> mountedContent = dwe::test_support::userContent();
  if (!mountedContent) {
    MESSAGE("DWE_CONTENT is not set: skipping the test on extracted content");
    return;
  }
  const std::filesystem::path& content = *mountedContent;
  const assets::DiskFileSystem disk;
  const auto packs = assets::findPacks(disk, content);
  REQUIRE_MESSAGE(packs.has_value(), testing::errorOf(packs));
  const auto opened = assets::openPacks(disk, packs->packs, dwe::assets::PackOrigin::Engine);
  REQUIRE_MESSAGE(opened.has_value(), testing::errorOf(opened));
  std::vector<assets::PackLocation> locations = opened->locations;
  locations.push_back({.fileSystem = &disk,
                       .root = DWE_GAME_PACK,
                       .fillsGaps = false,
                       .origin = assets::PackOrigin::Engine});
  const auto vfs = assets::VirtualFileSystem::mount(locations);
  REQUIRE_MESSAGE(vfs.has_value(), testing::errorOf(vfs));
  const auto ruleset = ruleset::loadRuleset(*vfs, ruleset::OriginalRuleset, partnerSectionChecks());
  REQUIRE_MESSAGE(ruleset.has_value(), testing::errorOf(ruleset));
  const auto rules = loadPartnerRules(*ruleset);
  REQUIRE_MESSAGE(rules.has_value(), testing::errorOf(rules));
  const auto table = loadSpeciesTable(*vfs, *ruleset);
  REQUIRE_MESSAGE(table.has_value(), testing::errorOf(table));

  std::size_t rookies = 0;
  for (const auto& [id, species] : table->species()) {
    CAPTURE(id);
    if (species.level == Level::None) {
      continue;
    }
    CHECK(species.sleepPattern >= 0);
    CHECK(static_cast<std::size_t>(species.sleepPattern) < rules->care.sleep.patterns.size());
    if (species.level != Level::Rookie) {
      continue;
    }
    ++rookies;
    Partner partner(*rules, *table, 1);
    ruleset::GameClock clock(ruleset::ClockRules{});
    REQUIRE(partner.lineage().start(id, testing::testStats(), clock).has_value());
    const ruleset::ClockAdvance day = clock.advanceFrames(24LL * 60 * 20);
    partner.tick(clock, day, {});
    CHECK(partner.alive());
    CHECK(partner.state().life.age == 1);
  }
  CHECK(rookies > 0);
  // The four eggs of the rebirth are the game pack's level 0 species, in the original's order
  // (REINCARNATE_BABY_TYPE), each hatching into a baby with setReincarnateStats' stats.
  REQUIRE(table->eggs().size() == 4);
  for (std::size_t egg = 0; egg < table->eggs().size(); ++egg) {
    const RebirthEgg& one = table->eggs()[egg];
    CAPTURE(one.id);
    CHECK(one.id == std::format("game:egg_{}", egg + 1));
    CHECK(one.shell == static_cast<std::int32_t>(egg));
    CHECK(one.skin.empty());
    const SpeciesCare* found = table->find(one.baby);
    REQUIRE(found != nullptr);
    CHECK(found->level == Level::Baby);
  }
  CHECK(table->eggs().front().baby == "bota");
  CHECK(table->eggs().front().stats.values ==
        std::array<std::int32_t, StatCount>{90, 110, 10, 11, 9, 10});
}

} // namespace dwe::game::partner
