#include <CoreYaml.hpp>
#include <EvolutionAdapter.hpp>
#include <GameSession.hpp>
#include <PartnerRewind.hpp>
#include <PartnerState.hpp>
#include <Ruleset.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "EvolutionRig.hpp"
#include "session_fixture.hpp"

using dwe::game::partner::Stat;
using dwe::game::partner::StatBlock;
using dwe::session::PartnerRewind;
using dwe::session::PartnerRewindRules;
using dwe::session::readPartnerRewindRules;
using dwe::session::testing::errorOf;
using namespace evolution_rig;

namespace {

dwe::ruleset::Section sectionOf(std::string_view text) {
  auto node = dwe::core::parseYaml(text);
  REQUIRE(node.has_value());
  return {.name = "partner_rewind",
          .owner = "test",
          .file = "partner_rewind.yaml",
          .node = std::move(*node)};
}

// A session with the evolution adapter and the partner extras, Devolve on in any run.
struct RewindGame {
  TestPacks packs;
  TableFixture fixture;
  EvolutionAdapter* evolution = nullptr;
  PartnerRewind* rewind = nullptr;
  std::unique_ptr<GameSession> session;

  RewindGame() {
    auto adapter = dwe::session::testing::evolutionAdapter(packs, fixture);
    evolution = adapter.get();
    auto made = std::make_unique<PartnerRewind>(evolution, nullptr);
    rewind = made.get();
    std::vector<std::unique_ptr<SessionSystem>> systems;
    systems.push_back(std::move(adapter));
    systems.push_back(std::move(made));
    session = dwe::session::testing::newGameWith(packs, std::move(systems));
    rewind->setRules(PartnerRewindRules{.devolve = true,
                                        .devolveNeedsNewGamePlus = false,
                                        .riteFromLevel = std::nullopt,
                                        .keepsake = {},
                                        .keepsakeHappiness = 0,
                                        .intro = {"save.machine_extras_intro"}});
  }

  void train(std::int32_t gain) const {
    changePartner(*session, [gain](PartnerState& state) {
      state.stats.base[Stat::Offense] += gain;
      state.stats.base[Stat::Hp] += gain;
      state.stats.currentHp = 1;
    });
  }

  [[nodiscard]] bool evolveTo(std::string_view species) const {
    return evolution->parts().actions.evolveByScript(*session, species).value_or(false);
  }

  [[nodiscard]] dwe::game::save::SaveFile saved() const {
    auto file = session->saves().saveFile();
    REQUIRE_MESSAGE(file.has_value(), errorOf(file));
    return std::move(*file);
  }

  void load(const dwe::game::save::SaveFile& file) const {
    const auto read = session->saves().loadFile(file);
    REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  }
};

// The partner_rewind section of `file` as a save from before the stats were recorded.
void dropRecordedStats(dwe::game::save::SaveFile& file) {
  auto& state = file.sections.at("partner_rewind").state;
  dwe::core::YamlNode old = dwe::core::YamlNode::mapping();
  for (const auto& entry : state.entries()) {
    if (entry.key != "line_stats" && entry.key != "arrived" && entry.key != "intro_seen") {
      old.set(entry.key, entry.value);
    }
  }
  state = std::move(old);
}

} // namespace

TEST_CASE("the partner extras read Devolve, the rite's level and its keepsake") {
  const auto rules = readPartnerRewindRules(sectionOf(R"(devolve: true
rite_from_level: 4
keepsake: some_item
keepsake_happiness: 20
)"));
  REQUIRE(rules.has_value());
  CHECK(rules->devolve);
  CHECK(rules->devolveNeedsNewGamePlus);
  CHECK(rules->riteFromLevel == 4);
  CHECK(rules->keepsake == "some_item");
  CHECK(rules->keepsakeHappiness == 20);
}

TEST_CASE("an empty partner_rewind section turns nothing on, and a wrong key fails") {
  const auto rules = readPartnerRewindRules(sectionOf("{}\n"));
  REQUIRE(rules.has_value());
  CHECK_FALSE(rules->devolve);
  CHECK_FALSE(rules->riteFromLevel.has_value());
  CHECK(rules->keepsake.empty());
  CHECK_FALSE(readPartnerRewindRules(sectionOf("devolve_twice: true\n")).has_value());
}

TEST_CASE("the partner extras read the intro's text keys") {
  const auto rules = readPartnerRewindRules(sectionOf(R"(rite_from_level: 4
intro: [save.machine_extras_intro, save.machine_extras_intro_rite]
)"));
  REQUIRE(rules.has_value());
  CHECK(rules->intro ==
        std::vector<std::string>{"save.machine_extras_intro", "save.machine_extras_intro_rite"});
}

TEST_CASE("devolve gives the form before the stats it arrived with, HP and MP full") {
  RewindGame game;
  const std::string first = game.session->partner().state().species;
  const StatBlock arrived = game.session->partner().state().stats.base;
  game.train(100);
  CHECK_FALSE(game.rewind->devolveTarget(*game.session).has_value());
  REQUIRE(game.evolveTo("species_b"));
  game.train(50);

  REQUIRE(game.rewind->devolveTarget(*game.session) == first);
  const auto devolved = game.rewind->devolve(*game.session);
  REQUIRE_MESSAGE(devolved.has_value(), errorOf(devolved));
  REQUIRE(*devolved);
  const auto& stats = game.session->partner().state().stats;
  CHECK(game.session->partner().state().species == first);
  CHECK(stats.base == arrived);
  CHECK(stats.currentHp == arrived[Stat::Hp]);
  CHECK(stats.currentMp == arrived[Stat::Mp]);
  CHECK_FALSE(game.rewind->devolveTarget(*game.session).has_value());
}

TEST_CASE("the recorded stats go in the save, and an old save's forms devolve as before") {
  RewindGame saving;
  const std::string first = saving.session->partner().state().species;
  const StatBlock arrived = saving.session->partner().state().stats.base;
  saving.train(100);
  REQUIRE(saving.evolveTo("species_b"));
  CHECK(saving.rewind->openIntro() == std::vector<std::string>{"save.machine_extras_intro"});
  CHECK(saving.rewind->openIntro().empty());
  auto file = saving.saved();

  RewindGame loading;
  loading.load(file);
  CHECK(loading.rewind->openIntro().empty());
  REQUIRE(loading.rewind->devolveTarget(*loading.session) == first);
  REQUIRE(loading.rewind->devolve(*loading.session).value_or(false));
  CHECK(loading.session->partner().state().stats.base == arrived);

  dropRecordedStats(file);
  RewindGame old;
  old.load(file);
  CHECK(old.rewind->openIntro().size() == 1);
  REQUIRE(old.rewind->devolveTarget(*old.session) == first);
  REQUIRE(old.rewind->devolve(*old.session).value_or(false));
  CHECK(old.session->partner().state().species == first);
  CHECK(old.session->partner().state().stats.base != arrived);
}

TEST_CASE("devolve and the rite keep the lineage, a save keeps it and an older save loads") {
  RewindGame game;
  game.rewind->setRules(PartnerRewindRules{.devolve = true,
                                           .devolveNeedsNewGamePlus = false,
                                           .riteFromLevel = 0,
                                           .keepsake = {},
                                           .keepsakeHappiness = 0,
                                           .intro = {}});
  const std::string first = game.session->partner().state().species;
  game.train(100);
  REQUIRE(game.evolveTo("species_b"));
  REQUIRE(game.rewind->devolve(*game.session).value_or(false));
  CHECK(game.session->partner().lineage().hasEverBeen("species_b"));
  CHECK(game.session->partner().lineage().formsInForce() == std::vector<std::string>{first});

  // The rite ends this life; the next one (LineageTests) needs a baby the test tables lack.
  REQUIRE(game.rewind->riteOffered(*game.session));
  game.rewind->rite(*game.session);
  game.session->clock().setSpeed(dwe::session::testing::SixtyGameHoursPerSecond);
  for (std::int32_t step = 0; step < 120 && game.session->partner().alive(); ++step) {
    game.session->tick(dwe::session::testing::Tick);
    (void)game.session->care().takePartnerEvents();
  }
  REQUIRE_FALSE(game.session->partner().alive());
  const auto lives = game.session->partner().state().lineage;
  REQUIRE(lives.size() == 1);
  CHECK(std::ranges::find(lives.front(), "species_b") != lives.front().end());
  CHECK(game.session->partner().lineage().hasEverBeen("species_b"));

  auto file = game.saved();
  RewindGame loading;
  loading.load(file);
  CHECK(loading.session->partner().state().lineage == lives);

  auto& partner = file.sections.at("partner").state;
  dwe::core::YamlNode older = dwe::core::YamlNode::mapping();
  for (const auto& entry : partner.entries()) {
    if (entry.key != "lineage") {
      older.set(entry.key, entry.value);
    }
  }
  partner = std::move(older);
  RewindGame old;
  old.load(file);
  CHECK(old.session->partner().state().lineage.empty());
  CHECK(old.session->partner().state().species == game.session->partner().state().species);
}
