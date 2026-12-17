// Player level perks (apps/docs/architecture/rulesets.md, «Player level perks») in the session.
#include <BattleAdapter.hpp>
#include <GameSession.hpp>
#include <SessionPerks.hpp>
#include <TamerPerks.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>

#include "BattleAdapterRig.hpp"
#include "SessionRig.hpp"

using dwe::ruleset::PerkKnobs;
using dwe::session::GameSession;
using dwe::session::perksInForce;
using dwe::session::regainOf;
using dwe::session::WalkClock;
using dwe::session::testing::errorOf;
using dwe::session::testing::TestPacks;
using dwe::session::testing::battle_rig::BattleRigAdapters;
using dwe::session::testing::battle_rig::sessionWithBattle;

namespace {

TestPacks perkPacks() {
  return TestPacks{
      {"rules/perked/ruleset.yaml",
       "id: perked\nname: perked\nversion: 0.1.0\ndescription: test\nextends: original\n"
       "sections:\n  - tamer_perks\n"},
      {"rules/perked/tamer_perks.yaml",
       "levels:\n"
       "  - { level: 1, move_regen_percent_per_hour: 6, learn_roll_bonus: 5 }\n"
       "  - { level: 3, battle_bits_percent: 10, birth_lifetime_hours: 12 }\n"
       "  - { level: 7, move_regen_percent_per_hour: 12 }\n"}};
}

// A new game on `rulesetId` with the made-up species and their eggs.
std::unique_ptr<GameSession> eggGame(const TestPacks& packs, std::string_view rulesetId) {
  dwe::session::SessionDesc desc = dwe::session::testing::testSessionDesc(packs.files());
  desc.rulesetId = std::string{rulesetId};
  desc.species = dwe::session::testing::madeUpTable();
  return dwe::session::testing::startedSession(std::move(desc));
}

// The same new game on the perked ruleset and on the original one, the player at `level`.
struct PerkedAndPlain {
  explicit PerkedAndPlain(std::int32_t level) {
    for (GameSession* session : both()) {
      session->progress().setTamerLevel(level);
    }
  }
  [[nodiscard]] std::array<GameSession*, 2> both() const { return {perked.get(), plain.get()}; }

  TestPacks packs = perkPacks();
  std::unique_ptr<GameSession> perked = eggGame(packs, "perked");
  std::unique_ptr<GameSession> plain = eggGame(packs, "original");
};

} // namespace

TEST_CASE("perks: the session's knobs follow the player level, the highest listed level wins") {
  const TestPacks packs = perkPacks();
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters, nullptr, "perked");
  session->progress().setTamerLevel(0);
  CHECK(perksInForce(*session) == PerkKnobs{});
  session->progress().setTamerLevel(3);
  CHECK(perksInForce(*session) == PerkKnobs{.moveRegenPercentPerHour = 6,
                                            .battleBitsPercent = 10,
                                            .learnRollBonus = 5,
                                            .birthLifetimeHours = 12});
  session->progress().setTamerLevel(8);
  CHECK(perksInForce(*session).moveRegenPercentPerHour == 12);
}

TEST_CASE("perks: the partner's fighter carries the learning roll and the bits change") {
  const TestPacks packs = perkPacks();
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters, nullptr, "perked");
  session->progress().setTamerLevel(3);
  auto partner = adapters.battle->fighters().partnerCombatant(*session);
  REQUIRE_MESSAGE(partner.has_value(), errorOf(partner));
  CHECK(partner->learnRollBonus == 5);
  CHECK(partner->wonBitsPercent == 10);

  const TestPacks plainPacks;
  BattleRigAdapters plainAdapters;
  auto plain = sessionWithBattle(plainPacks, plainAdapters);
  plain->progress().setTamerLevel(3);
  auto none = plainAdapters.battle->fighters().partnerCombatant(*plain);
  REQUIRE_MESSAGE(none.has_value(), errorOf(none));
  CHECK(none->learnRollBonus == 0);
  CHECK(none->wonBitsPercent == 0);
}

TEST_CASE("perks: a new egg gets the lifetime perk") {
  const PerkedAndPlain games{3};
  for (GameSession* session : games.both()) {
    dwe::session::testing::session_rig::rebirthInStory(*session, 0);
  }
  CHECK(games.perked->partner().state().life.remainingLifetime ==
        games.plain->partner().state().life.remainingLifetime + 12);
}

TEST_CASE("perks: only the game minutes the player walks count toward a walked hour") {
  WalkClock clock;
  CHECK(clock.step(true, 0) == 0);
  CHECK(clock.step(false, 59) == 0);
  CHECK(clock.step(false, 30) == 0);
  CHECK(clock.step(true, 1) == 1);
  CHECK(clock.step(true, 125) == 2);
  CHECK(clock.step(true, 55) == 1);
}

TEST_CASE("perks: the walking regen is a share of the max, at least 1") {
  CHECK(regainOf(200, 6) == 12);
  CHECK(regainOf(10, 6) == 1);
  CHECK(regainOf(10, 0) == 0);
  CHECK(regainOf(0, 6) == 0);
}

TEST_CASE("perks: without a field the player never walks, so the partner regains nothing more") {
  const PerkedAndPlain games{7};
  for (GameSession* session : games.both()) {
    dwe::session::testing::changePartner(
        *session, [](dwe::game::partner::PartnerState& state) { state.stats.currentHp = 1; });
    session->clock().setSpeed(dwe::session::testing::SixtyGameHoursPerSecond);
    (void)dwe::session::testing::session_rig::play(*session, 0.1);
  }
  CHECK(games.perked->partner().state().stats.currentHp ==
        games.plain->partner().state().stats.currentHp);
}
