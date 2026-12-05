// The closing criterion of phase 3: the loop of raising,
// training, battling and evolving plays on the `original` ruleset, end to end, through the game's
// session and systems, with a fast clock. It needs the user's extracted disc (DWE_CONTENT): the
// species, the evolution charts and the map's fighters are the original's.
#include <DigimonTable.hpp>
#include <EvolutionAdapter.hpp>
#include <EvolutionResult.hpp>
#include <EvolutionRules.hpp>
#include <EvolutionTables.hpp>
#include <FieldRules.hpp>
#include <GameClock.hpp>
#include <GameContent.hpp>
#include <Inventory.hpp>
#include <ItemEffect.hpp>
#include <ItemEffects.hpp>
#include <ItemTable.hpp>
#include <MapDocument.hpp>
#include <Partner.hpp>
#include <PartnerState.hpp>
#include <RulesetStore.hpp>
#include <SimHeadlessSession.hpp>
#include <TestSupportUserAssets.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <ostream>
#include <string>
#include <utility>

#include "LoopAim.hpp"
#include "LoopCarer.hpp"

namespace dwe::sim {

namespace {

using namespace looptest;

// The seeds the loop plays: each one is a different raising (in the sixth the partner falls sick),
// and every one must reach the same form.
constexpr std::array<std::uint64_t, 6> LoopSeeds{1, 2, 3, 4, 5, 6};
// The fast clock: a game hour per real second (GameClock::setSpeed).
constexpr double FastClock = 60.0;
// The carer looks at the partner once every game minute, as a player would.
constexpr std::int64_t CarerTurnMinutes = 1;
// Extra game days the loop may play past the rookie fallback's hours before it gives up.
constexpr std::int64_t SpareDays = 2;

std::int64_t framesPerHour(const ruleset::GameClock& clock) {
  return clock.rules().framesPerMinute * ruleset::MinutesPerHour;
}

// The item that surely cures the sickness or the injury: a medicine whose cure covers its whole
// roll (item.c: handleMedicineHealing).
std::optional<std::string> sureCureOf(const assets::ItemTable& items,
                                      const game::inventory::ItemEffects& effects,
                                      partner::Condition condition) {
  for (const assets::ItemEntry& item : items.entries()) {
    const auto effect = effects.resolve(item.id);
    if (!effect || !effect->medicine) {
      continue;
    }
    const game::inventory::Medicine& medicine = *effect->medicine;
    const bool sure =
        condition == partner::Condition::Sick
            ? medicine.sicknessRoll > 0 && medicine.sicknessCure >= medicine.sicknessRoll
            : medicine.injuryRoll > 0 && medicine.injuryCure >= medicine.injuryRoll;
    if (sure) {
      return item.id;
    }
  }
  return std::nullopt;
}

// The battle the debug trigger starts on the map the field starts on (apps/game: battle("")): its
// first NPC that can fight.
session::BattleRequest startMapBattle(const assets::MapDocument& map,
                                      const assets::DigimonTable& species) {
  session::BattleRequest request;
  request.map = map.id;
  for (const assets::MapNpc& npc : map.npcs) {
    const assets::DigimonRow* row = npc.digimon ? species.find(*npc.digimon) : nullptr;
    if (row == nullptr || npc.hp <= 0) {
      continue;
    }
    const glm::vec3 spawn = assets::toWorldPosition(npc.position);
    auto enemy = game::battle::enemyFromMap(
        *row, npc,
        {.x = static_cast<std::int32_t>(spawn.x), .z = static_cast<std::int32_t>(spawn.z)});
    REQUIRE_MESSAGE(enemy.has_value(), errorOf(enemy));
    request.enemies.push_back(std::move(*enemy));
    break;
  }
  REQUIRE_FALSE(request.enemies.empty());
  return request;
}

// The real seconds of a carer's turn at the fast clock.
double turnSeconds(const ruleset::ClockRules& clock) {
  return static_cast<double>(CarerTurnMinutes * clock.framesPerMinute) /
         (clock.framesPerSecond * FastClock);
}

// The medicines that surely cure the sickness and the injury in the extracted game's bag.
LoopCarer::Medicines sureCures(const HeadlessSessions& sessions, const ruleset::Ruleset& rules) {
  REQUIRE(sessions.tables().items.has_value());
  REQUIRE(sessions.tables().itemEffects.has_value());
  const auto bag = game::inventory::inventoryFromRuleset(rules);
  REQUIRE_MESSAGE(bag.has_value(), errorOf(bag));
  const game::inventory::ItemEffects effects{*sessions.tables().itemEffects, bag->rules().effects};
  const auto sicknessCure = sureCureOf(*sessions.tables().items, effects, partner::Condition::Sick);
  const auto injuryCure =
      sureCureOf(*sessions.tables().items, effects, partner::Condition::Injured);
  REQUIRE(sicknessCure.has_value());
  REQUIRE(injuryCure.has_value());
  return {.sickness = sicknessCure.value_or(std::string{}),
          .injury = injuryCure.value_or(std::string{})};
}

// The battle of the map the field starts on.
session::BattleRequest firstBattle(const assets::VirtualFileSystem& files,
                                   const HeadlessSessions& sessions) {
  const auto warps = game::field::loadFieldWarps(files);
  REQUIRE_MESSAGE(warps.has_value(), errorOf(warps));
  const auto map = assets::loadMapDocument(files, warps->startMap);
  REQUIRE_MESSAGE(map.has_value(), errorOf(map));
  REQUIRE(sessions.tables().digimon.has_value());
  return startMapBattle(*map, *sessions.tables().digimon);
}

// What the loop of every seed reads.
struct LoopSetup {
  const HeadlessSessions* sessions = nullptr;
  const evolution::EvolutionTables* tables = nullptr;
  const evolution::EvolutionRules* evolutionRules = nullptr;
  const ruleset::ClockRules* clockRules = nullptr;
  session::BattleRequest battle;
  LoopCarer::Medicines medicines;
};

// A loop played: the partner it started with, the form the carer aimed at, the partner's state on
// the turn before it evolved and what the carer did.
struct PlayedLoop {
  std::string start;
  AimedForm aim;
  partner::PartnerState beforeEvolution;
  LoopTally tally;
};

// The loop, a carer's turn at a time, until the partner evolves or the rookie fallback's hours are
// long past.
PlayedLoop playLoop(HeadlessGame& game, const LoopSetup& setup) {
  session::GameSession& session = *game.session;
  // A new game: the partner of the new_game section (main.c: initializePartner).
  const std::string start = session.partner().state().species;
  CHECK(start == session.rules().sessionRules().newGame.partner);
  const auto startForm = setup.tables->find(start);
  REQUIRE(startForm.has_value());
  REQUIRE(setup.tables->levelOf(*startForm) == evolution::Level::Rookie);
  const auto aim = aimedFormOf(*setup.tables, *startForm);
  REQUIRE(aim.has_value());
  const auto course = courseFor(session.rules().partnerRules().training, aim->stat);
  REQUIRE(course.has_value());
  const std::int64_t bound =
      session.clock().elapsedFrames() +
      ((setup.evolutionRules->fallback.rookieHours + (SpareDays * ruleset::HoursPerDay)) *
       framesPerHour(session.clock()));
  LoopCarer carer{game, *aim, *course, setup.battle, setup.medicines};
  partner::PartnerState beforeEvolution = session.partner().state();
  while (session.partner().state().species == start && session.clock().elapsedFrames() < bound) {
    beforeEvolution = session.partner().state();
    carer.turn(turnSeconds(*setup.clockRules));
  }
  return {.start = start, .aim = *aim, .beforeEvolution = beforeEvolution, .tally = carer.tally()};
}

// The partner evolved, at the periodic check, into the form the care aimed at: it scored its pass
// points before the rookie fallback's hours (evolution.c: getRookieEvolutionTarget).
void checkEvolution(HeadlessGame& game, const LoopSetup& setup, const PlayedLoop& played) {
  const evolution::EvolutionTables& tables = *setup.tables;
  const AimedForm& aim = played.aim;
  const auto evolutions = game.evolution->parts().record.takeEvolutions();
  const partner::PartnerState& ended = game.session->partner().state();
  CAPTURE(ended.species);
  CAPTURE(ended.evolution.hours);
  CAPTURE(ended.evolution.careMistakes);
  CAPTURE(ended.mood.discipline);
  CAPTURE(ended.stats.base[aim.stat]);
  REQUIRE(evolutions.size() == 1);
  const evolution::EvolutionResult& evolved = evolutions.front();
  CHECK(evolved.reason == evolution::EvolutionReason::Normal);
  const evolution::StatReference* reference = tables.statReference(aim.form);
  const evolution::Species loaded = reference == nullptr ? aim.form : reference->loads;
  CHECK(evolved.target == loaded);
  CHECK(game.session->partner().state().species == tables.idOf(loaded));
  CHECK(tables.levelOf(loaded) == evolution::Level::Champion);
  CHECK(played.beforeEvolution.evolution.hours < setup.evolutionRules->fallback.rookieHours);
  CHECK(pointsFor(*aim.requirement, *setup.evolutionRules, played.beforeEvolution, aim.stat) >=
        setup.evolutionRules->requirements.passPoints);
}

void reportLoop(std::uint64_t seed, const HeadlessGame& game, const PlayedLoop& played) {
  const LoopTally& tally = played.tally;
  const partner::PartnerState& before = played.beforeEvolution;
  MESSAGE("seed " << seed << ": " << played.start << " -> "
                  << game.session->partner().state().species << " after " << before.evolution.hours
                  << " h; meals " << tally.meals << ", toilets " << tally.toilets << ", sleeps "
                  << tally.sleeps << ", trainings " << tally.trainings << ", scolds "
                  << tally.scolds << ", cures " << tally.cures << ", battles " << tally.battles
                  << " (" << tally.victories << " won), care mistakes "
                  << before.evolution.careMistakes << ", discipline " << before.mood.discipline
                  << ", weight " << before.weight);
}

} // namespace

// Runs only when DWE_CONTENT names a content folder (packages/tooling/dev.sh mounts it).
TEST_CASE(
    "the user's disc, extracted: raising, training and battling the first partner evolves it as the original") {
  const std::optional<std::filesystem::path> mountedFolder = dwe::test_support::userContent();
  if (!mountedFolder) {
    MESSAGE("DWE_CONTENT is not set: skipping the game loop on extracted content");
    return;
  }
  const auto mounted = content::GameContent::mount(*mountedFolder, {});
  REQUIRE_MESSAGE(mounted.has_value(), errorOf(mounted));
  const assets::VirtualFileSystem& files = (*mounted)->files();
  auto store = ruleset::RulesetStore::load(files, ruleset::OriginalRuleset);
  REQUIRE_MESSAGE(store.has_value(), errorOf(store));
  const ruleset::Ruleset& rules = store->current();
  const ScenarioContext context{
      .files = &files, .rules = &rules, .days = 1, .speed = FastClock, .parameters = nullptr};
  const auto sessions = HeadlessSessions::prepare(context);
  REQUIRE_MESSAGE(sessions.has_value(), errorOf(sessions));
  REQUIRE(sessions->tables().evolution.has_value());
  const auto evolutionSection = rules.requireSection(evolution::EvolutionSection);
  REQUIRE_MESSAGE(evolutionSection.has_value(), errorOf(evolutionSection));
  const auto evolutionRules = evolution::readEvolutionRules(**evolutionSection);
  REQUIRE_MESSAGE(evolutionRules.has_value(), errorOf(evolutionRules));
  const auto clockRules = ruleset::readClockRules(rules);
  REQUIRE_MESSAGE(clockRules.has_value(), errorOf(clockRules));
  const LoopSetup setup{.sessions = &*sessions,
                        .tables = &*sessions->tables().evolution,
                        .evolutionRules = &*evolutionRules,
                        .clockRules = &*clockRules,
                        .battle = firstBattle(files, *sessions),
                        .medicines = sureCures(*sessions, rules)};

  for (const std::uint64_t seed : LoopSeeds) {
    CAPTURE(seed);
    auto game = setup.sessions->startGame(seed);
    REQUIRE_MESSAGE(game.has_value(), errorOf(game));
    const PlayedLoop played = playLoop(*game, setup);
    // Every part of the loop was played.
    CHECK(played.tally.meals > 0);
    CHECK(played.tally.toilets > 0);
    CHECK(played.tally.sleeps > 0);
    CHECK(played.tally.trainings > 0);
    CHECK(played.tally.battles > 0);
    checkEvolution(*game, setup, played);
    reportLoop(seed, *game, played);
  }
}

} // namespace dwe::sim
