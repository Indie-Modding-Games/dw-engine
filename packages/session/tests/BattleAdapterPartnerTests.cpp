#include <BattleAdapter.hpp>
#include <DigimonTable.hpp>
#include <EvolutionAdapter.hpp>
#include <GameSession.hpp>
#include <PartnerMoves.hpp>
#include <PartnerState.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "BattleAdapterRig.hpp"
#include "adapter_fixture.hpp"

using dwe::assets::DigimonRow;
using dwe::game::battle::BattleResult;
using dwe::game::partner::PartnerState;
using dwe::game::partner::Stat;
using dwe::session::GameSession;
using dwe::session::PartnerMoves;
using dwe::session::SessionSystem;
using dwe::session::testing::changePartner;
using dwe::session::testing::errorOf;
using dwe::session::testing::newGameWith;
using dwe::session::testing::TestPacks;
using dwe::session::testing::battle_rig::BattleRigAdapters;
using dwe::session::testing::battle_rig::battleSystems;
using dwe::session::testing::battle_rig::FinisherPosition;
using dwe::session::testing::battle_rig::sessionWithBattle;
using dwe::session::testing::battle_rig::ShotPosition;
using dwe::session::testing::battle_rig::victory;

namespace {

// A session with the evolution adapter on `fixture`'s forms counting the battle adapter's learned
// moves.
std::unique_ptr<GameSession>
sessionWithEvolutionAndBattle(const TestPacks& packs,
                              const dwe::game::evolution::testing::TableFixture& fixture,
                              BattleRigAdapters& adapters) {
  auto evolution = dwe::session::testing::evolutionAdapter(packs, fixture);
  std::vector<std::unique_ptr<SessionSystem>> systems =
      battleSystems(packs, adapters, evolution.get());
  evolution->parts().sources.setMoveSource(*adapters.battle);
  systems.insert(systems.begin(), std::move(evolution));
  return newGameWith(packs, std::move(systems));
}

// A new game's moves: only `technique` learned, equipped by its position in the species' list,
// and the list's last finisher.
void checkNewGameMoves(const PartnerMoves& moves, const std::string& technique,
                       dwe::session::MoveSlot position) {
  CHECK(moves.learned == std::vector<std::string>{technique});
  CHECK(moves.equipped.at(0) == position);
  CHECK_FALSE(moves.equipped.at(1).has_value());
  CHECK_FALSE(moves.equipped.at(2).has_value());
  CHECK(moves.equipped.at(dwe::game::battle::FinisherSlot) == FinisherPosition);
}

} // namespace

TEST_CASE(
    "a new game's partner learns and equips its first technique and equips the last finisher of its list") {
  const TestPacks packs;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters);
  checkNewGameMoves(adapters.battle->moveBook().moves(), "punch", 0);
}

TEST_CASE("a partner of a species that lists no move fights with its namesake's moves") {
  const TestPacks packs;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters);
  const DigimonRow* copy = adapters.battle->tables().species().rowOf("agum_copy");
  REQUIRE(copy != nullptr);
  CHECK(copy->id == "agum_copy");
  CHECK(copy->moves == adapters.battle->tables().species().rowOf("agum")->moves);
  // The table itself keeps the enemy's row as it is.
  CHECK_FALSE(
      dwe::assets::listsMoves(*adapters.battle->tables().species().table()->find("agum_copy")));
}

TEST_CASE("a partner of a story scene's copy fights with its namesake's moves, not the filler") {
  const TestPacks packs;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters);
  const auto& rows = adapters.battle->tables().species();
  const DigimonRow* scene = rows.rowOf("agum_scene");
  REQUIRE(scene != nullptr);
  CHECK(scene->moves == rows.rowOf("agum")->moves);
  // The table keeps the scene's row, and a character with no namesake keeps its filler.
  CHECK(dwe::assets::listsFillerMoves(*rows.table()->find("agum_scene")));
  CHECK(dwe::assets::listsFillerMoves(*rows.rowOf("elder")));
}

TEST_CASE("a new game's partner of a species with its own position learns and equips that one") {
  // partner_impl.c: initializePartner: the second starting species equips and learns position 2.
  const TestPacks packs;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters);
  REQUIRE(
      session->rules().store().setValue("partner_moves", "new_game_species_slots", "{agum: 2}"));
  // The session reads changed rules on its next tick.
  session->tick(0.0);
  REQUIRE(session->startNewGame());
  checkNewGameMoves(adapters.battle->moveBook().moves(), "dynamite_kick", 2);
  // Another species keeps new_game_slot.
  REQUIRE(session->rules().store().setValue("partner_moves", "new_game_species_slots", "{foe: 2}"));
  session->tick(0.0);
  REQUIRE(session->startNewGame());
  CHECK(adapters.battle->moveBook().moves().learned == std::vector<std::string>{"punch"});
  CHECK(adapters.battle->moveBook().moves().equipped.at(0) == 0);
}

TEST_CASE(
    "the evolution requirements count the learned moves below the evolution section's limit") {
  // evolution.c: getNumMasteredMoves; the rookie's check hour is check_hours.rookie (72).
  constexpr std::int32_t RookieHours = 72;
  dwe::game::evolution::testing::TableFixture fixture;
  fixture.setPath("agum", {"species_d"});
  // A champion target asks for a stat (the rookie's pick averages them), and its bonus is two
  // learned moves.
  fixture.requirement("species_d").offense = 1;
  fixture.requirement("species_d").techs = 2;
  // The session composes one move table for both systems: the evolution's names the battle's moves
  // alike.
  fixture.moves.at(0).id = "punch";
  fixture.moves.at(46).id = "dynamite_kick";
  fixture.moves.at(119).id = "move_121";
  // The new game's technique and one more, but the second is past the 64 moves the original counts.
  const auto speciesAfterLearning = [&](const std::string& move) {
    const TestPacks packs;
    BattleRigAdapters adapters;
    auto session = sessionWithEvolutionAndBattle(packs, fixture, adapters);
    BattleResult result = victory();
    result.learnedMoves = {move};
    REQUIRE(adapters.battle->finish(*session, result).has_value());
    REQUIRE(dwe::session::knows(adapters.battle->moveBook().moves(), move));
    changePartner(*session, [](PartnerState& state) { state.evolution.hours = RookieHours - 1; });
    session->clock().setSpeed(dwe::session::testing::GameHourPerSecond);
    session->tick(1.0);
    return session->partner().state().species;
  };
  CHECK(speciesAfterLearning("move_121") == "agum");
  CHECK(speciesAfterLearning("dynamite_kick") == "species_d");
}

TEST_CASE("the partner fights with its stats, HP, MP and the moves at its equipped positions") {
  const TestPacks packs;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters);
  changePartner(*session, [](PartnerState& state) { state.stats.currentHp = 77; });
  const auto fighter = adapters.battle->fighters().partnerCombatant(*session);
  REQUIRE_MESSAGE(fighter.has_value(), errorOf(fighter));
  const auto& base = session->partner().state().stats.base;
  CHECK(fighter->species == "agum");
  CHECK(fighter->stats.maxHp == base[Stat::Hp]);
  CHECK(fighter->stats.brain == base[Stat::Brain]);
  CHECK(fighter->hp == 77);
  CHECK(fighter->moves.at(0) == "punch");
  CHECK_FALSE(fighter->moves.at(1).has_value());
  CHECK(fighter->moves.at(dwe::game::battle::FinisherSlot) == "big_finish");
}

TEST_CASE("the partner fights with its own charge mode, 0 unless something changed it") {
  // battle_setup.c: BTL_initializeCombat keeps PARTNER_ENTITY's chargeMode, 0 in every measured
  // state of the original (new game, the forest fight, later saves).
  const TestPacks packs;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters);
  const auto usual = adapters.battle->fighters().partnerCombatant(*session);
  REQUIRE_MESSAGE(usual.has_value(), errorOf(usual));
  CHECK(usual->chargeMode == dwe::game::battle::ChargeMode::Aggressive);
  changePartner(*session, [](PartnerState& state) { state.stats.chargeMode = 2; });
  const auto cautious = adapters.battle->fighters().partnerCombatant(*session);
  REQUIRE_MESSAGE(cautious.has_value(), errorOf(cautious));
  CHECK(cautious->chargeMode == dwe::game::battle::ChargeMode::Cautious);
}

TEST_CASE("a loaded partner without any technique of its species learns and equips the weakest") {
  const TestPacks packs;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters);
  auto& moves = adapters.battle->moveBook().moves();
  const PartnerMoves started = moves;

  SUBCASE("one that evolved into a form that taught it nothing") {
    moves.learned = {"move_121"};
    moves.equipped.at(0) = std::nullopt;
    adapters.battle->moveBook().teachWithoutTechniques(*session);
    CHECK(moves.equipped.at(0).has_value());
    CHECK(moves.learned.size() == 2);
    CHECK(moves.equipped.at(dwe::game::battle::FinisherSlot) == FinisherPosition);
    CHECK(adapters.battle->moveBook().canFinishTechniqueEdit(*session));
  }
  SUBCASE("one that fights already stays as it is") {
    adapters.battle->moveBook().teachWithoutTechniques(*session);
    CHECK(moves == started);
  }
  SUBCASE("one that knows a technique equips it in the menu") {
    moves.equipped.at(0) = std::nullopt;
    adapters.battle->moveBook().teachWithoutTechniques(*session);
    CHECK_FALSE(moves.equipped.at(0).has_value());
  }
}

TEST_CASE("loading a game gives a partner without techniques one, through the evolution") {
  const TestPacks packs;
  BattleRigAdapters adapters;
  const dwe::game::evolution::testing::TableFixture fixture;
  auto session = sessionWithEvolutionAndBattle(packs, fixture, adapters);
  auto& moves = adapters.battle->moveBook().moves();
  moves.learned.clear();
  moves.equipped.at(0) = std::nullopt;
  const auto saved = session->saves().saveFile();
  REQUIRE(saved);
  REQUIRE(session->saves().loadFile(*saved));
  CHECK(moves.equipped.at(0).has_value());
}

TEST_CASE("only learned techniques are equipped, at positions the species has a move at") {
  const TestPacks packs;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters);
  CHECK_FALSE(adapters.battle->moveBook().equip(*session, 1, ShotPosition).has_value());
  CHECK_FALSE(adapters.battle->moveBook().equip(*session, 1, 5).has_value());
  // Only the places of the equipped moves exist: the fifth technique's place is none's.
  CHECK_FALSE(adapters.battle->moveBook().equip(*session, 5, 0).has_value());
  REQUIRE(adapters.battle->finish(*session, victory()).has_value());
  REQUIRE(adapters.battle->moveBook().equip(*session, 1, 2).has_value());
  REQUIRE(adapters.battle->moveBook().equip(*session, 2, std::nullopt).has_value());
  CHECK(adapters.battle->moveBook().moves().equipped.at(1) == 2);
}
