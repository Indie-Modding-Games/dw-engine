#include <BattleAdapter.hpp>
#include <BattleBoostedMoves.hpp>
#include <CatalogCache.hpp>
#include <FileSystem.hpp>
#include <GameSession.hpp>
#include <PartnerState.hpp>
#include <TestSupportUserAssets.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "session_fixture.hpp"

using dwe::game::partner::PartnerState;
using dwe::game::partner::Stat;
using dwe::session::BattleAdapter;
using dwe::session::BattleAdapterDesc;
using dwe::session::GameSession;
using dwe::session::SessionSystem;
using dwe::session::testing::errorOf;

namespace {

// A session on the user's extracted content and the game pack, with only the battle adapter.
struct ExtractedSession {
  dwe::assets::DiskFileSystem disk;
  std::optional<dwe::assets::VirtualFileSystem> files;
  BattleAdapter* battle = nullptr;
  std::unique_ptr<GameSession> session;
};

// Nothing when DWE_CONTENT is not set (packages/tooling/dev.sh mounts it).
std::unique_ptr<ExtractedSession> extractedSession(std::string_view rulesetId = "original") {
  const std::optional<std::filesystem::path> mountedFolder = dwe::test_support::userContent();
  if (!mountedFolder) {
    return nullptr;
  }
  auto made = std::make_unique<ExtractedSession>();
  std::vector<dwe::assets::PackLocation> locations{
      dwe::assets::PackLocation{.fileSystem = &made->disk,
                                .root = *mountedFolder / "base",
                                .fillsGaps = false,
                                .origin = dwe::assets::PackOrigin::Engine},
      dwe::assets::PackLocation{.fileSystem = &made->disk,
                                .root = DWE_GAME_PACK,
                                .fillsGaps = false,
                                .origin = dwe::assets::PackOrigin::Engine}};
  // The disc species' tables, as the game makes them from their folders.
  const auto species = dwe::assets::addCatalogPack(locations);
  REQUIRE_MESSAGE(species.has_value(), errorOf(species));
  auto files = dwe::assets::VirtualFileSystem::mount(locations);
  REQUIRE_MESSAGE(files.has_value(), errorOf(files));
  made->files = std::move(*files);
  // The species and moves tables come from the packs.
  BattleAdapterDesc desc{};
  desc.files = &*made->files;
  auto battle = std::make_unique<BattleAdapter>(std::move(desc));
  made->battle = battle.get();
  std::vector<std::unique_ptr<SessionSystem>> systems;
  systems.push_back(std::move(battle));
  auto session = GameSession::create({.files = &*made->files,
                                      .rulesetId = std::string{rulesetId},
                                      .rules = std::nullopt,
                                      .species = nullptr,
                                      .seed = 7,
                                      .storage = nullptr,
                                      .gameVersion = "test",
                                      .wallClock = [] { return dwe::session::testing::SaveDate; },
                                      .systems = std::move(systems)});
  REQUIRE_MESSAGE(session.has_value(), errorOf(session));
  made->session = std::move(*session);
  return made;
}

// The stats the new-game script (dg 193, set_stat 0..7) leaves the partner with.
struct StartingStats {
  std::int32_t offense = 0;
  std::int32_t defense = 0;
  std::int32_t speed = 0;
  std::int32_t brain = 0;
  std::int32_t hp = 0;
  std::int32_t mp = 0;
};

void checkStartingPartner(const PartnerState& partner, const StartingStats& expected) {
  CHECK(partner.stats.base[Stat::Offense] == expected.offense);
  CHECK(partner.stats.base[Stat::Defense] == expected.defense);
  CHECK(partner.stats.base[Stat::Speed] == expected.speed);
  CHECK(partner.stats.base[Stat::Brain] == expected.brain);
  CHECK(partner.stats.base[Stat::Hp] == expected.hp);
  CHECK(partner.stats.base[Stat::Mp] == expected.mp);
  CHECK(partner.stats.currentHp == expected.hp);
  CHECK(partner.stats.currentMp == expected.mp);
  // partner_impl.c: initializePartner, measured in the original with the second starting species:
  // discipline and happiness 50, 360 hours of life, 3 lives.
  CHECK(partner.mood.discipline == 50);
  CHECK(partner.mood.happiness == 50);
  CHECK(partner.life.remainingLifetime == 360);
  CHECK(partner.life.lives == 3);
  CHECK(partner.life.age == 0);
}

} // namespace

TEST_CASE("the user's disc, extracted: every boosted pick is a technique its species can learn") {
  // Every species as a partner (todas) gives the character models the move rows they fight with.
  const auto extracted = extractedSession("todas");
  if (!extracted) {
    MESSAGE("DWE_CONTENT is not set: skipping the boosted picks on extracted content");
    return;
  }
  const dwe::ruleset::Section* section =
      extracted->session->rules().store().current().section(dwe::game::battle::BoostedMovesSection);
  REQUIRE(section != nullptr);
  const auto rules = dwe::game::battle::readBoostedMoveRules(*section);
  REQUIRE_MESSAGE(rules.has_value(), errorOf(rules));
  const auto& catalog = extracted->battle->tables().catalog();
  for (const auto& [species, move] : rules->species) {
    CAPTURE(species);
    CAPTURE(move);
    CHECK(extracted->battle->tables().forms().boostedMoveOf(species) == move);
    const auto ref = catalog.find(move);
    REQUIRE(ref.has_value());
    CHECK(catalog.at(*ref).learnable);
    CHECK_FALSE(catalog.at(*ref).finisher);
  }
}

TEST_CASE(
    "the user's disc, extracted: the first partner starts with its first technique and its finisher") {
  const auto extracted = extractedSession();
  if (!extracted) {
    MESSAGE("DWE_CONTENT is not set: skipping the partner's moves on extracted content");
    return;
  }
  const auto started = extracted->session->startNewGame();
  REQUIRE_MESSAGE(started.has_value(), errorOf(started));
  const auto fighter = extracted->battle->fighters().partnerCombatant(*extracted->session);
  REQUIRE_MESSAGE(fighter.has_value(), errorOf(fighter));
  // partner_impl.c: initializePartner(3): moves[0] = 0x2E with learnMove(2); the finisher is the
  // list's last.
  CHECK(extracted->battle->moveBook().moves().learned == std::vector<std::string>{"spit_fire"});
  CHECK(fighter->moves.at(0) == "spit_fire");
  CHECK_FALSE(fighter->moves.at(1).has_value());
  CHECK_FALSE(fighter->moves.at(2).has_value());
  CHECK(fighter->moves.at(dwe::game::battle::FinisherSlot) == "pepper_breath");
  checkStartingPartner(
      extracted->session->partner().state(),
      {.offense = 80, .defense = 60, .speed = 70, .brain = 70, .hp = 800, .mp = 600});
}

TEST_CASE(
    "the user's disc, extracted: the second starting partner starts with its position-2 technique") {
  const auto extracted = extractedSession();
  if (!extracted) {
    MESSAGE("DWE_CONTENT is not set: skipping the second starting partner on extracted content");
    return;
  }
  // The opening's second answer (main.c: main, readPStat(0xFE) != 0).
  dwe::session::NewGameChoice choice{};
  choice.partner = "gabu";
  const auto started = extracted->session->startNewGame(choice);
  REQUIRE_MESSAGE(started.has_value(), errorOf(started));
  const auto fighter = extracted->battle->fighters().partnerCombatant(*extracted->session);
  REQUIRE_MESSAGE(fighter.has_value(), errorOf(fighter));
  // partner_impl.c: initializePartner(0x11): moves[0] = 0x30 with learnMove(0x2B). Measured in the
  // original: moves = [0x30, 0xFF, 0xFF, 0x35], learnedMoves = [0, 0x800] (move 43 only). Position
  // 0 would be a 155-power move against this one's 52.
  CHECK(extracted->battle->moveBook().moves().learned == std::vector<std::string>{"sonic_jab"});
  CHECK(fighter->moves.at(0) == "sonic_jab");
  CHECK_FALSE(fighter->moves.at(1).has_value());
  CHECK_FALSE(fighter->moves.at(2).has_value());
  CHECK(fighter->moves.at(dwe::game::battle::FinisherSlot) == "blue_blaster");
  // dg 193: the other run of the IF (var[103] != 3).
  checkStartingPartner(
      extracted->session->partner().state(),
      {.offense = 70, .defense = 80, .speed = 60, .brain = 70, .hp = 700, .mp = 700});
  // RAISE_DATA[0x11], measured: energy 25, weight 15, poop level 24.
  const PartnerState& partner = extracted->session->partner().state();
  CHECK(partner.hunger.energy == 25);
  CHECK(partner.weight == 15);
  CHECK(partner.toilet.poopLevel == 24);
  CHECK(partner.sleep.sleepyHour == 22);
  CHECK(partner.sleep.wakeHour == 7);
}

TEST_CASE(
    "the user's disc, extracted: learn_all teaches each starting partner its species' moves") {
  struct Expected {
    std::string_view species;
    std::vector<std::string> learned;
  };
  // Their lists without the finisher (pepper_breath, blue_blaster); dynamite_kick comes with
  // dynamite_kick_48 (utils2.c: learnMove).
  const std::array<Expected, 2> partners{
      Expected{"agum",
               {"fire_tower", "heat_laser", "magma_bomb", "muscle_charge", "red_inferno",
                "sonic_jab", "spit_fire"}},
      Expected{"gabu",
               {"dynamite_kick", "dynamite_kick_48", "fire_tower", "heat_laser", "megaton_punch",
                "sonic_jab", "tremar", "war_cry"}}};
  for (const Expected& partner : partners) {
    CAPTURE(partner.species);
    const auto extracted = extractedSession();
    if (!extracted) {
      MESSAGE("DWE_CONTENT is not set: skipping learn_all on extracted content");
      return;
    }
    dwe::session::NewGameChoice choice{};
    choice.partner = std::string{partner.species};
    const auto started = extracted->session->startNewGame(choice);
    REQUIRE_MESSAGE(started.has_value(), errorOf(started));
    const std::vector<std::string> learned = extracted->battle->moveBook().learnAllMoves(*extracted->session);
    std::vector<std::string> known = extracted->battle->moveBook().moves().learned;
    std::ranges::sort(known);
    CHECK(known == partner.learned);
    // The starting technique was known already.
    CHECK(learned.size() == partner.learned.size() - 1);
    CHECK(extracted->battle->moveBook().learnAllMoves(*extracted->session).empty());
  }
}
