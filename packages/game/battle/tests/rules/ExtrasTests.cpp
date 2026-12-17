#include <BattleStrategies.hpp>
#include <BattleWildEvolution.hpp>
#include <DigimonTable.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

#include "../fixture.hpp"
#include "mechanics/decisions/usability.hpp"

using namespace battle_test;

namespace {

BattleExtraRules extrasOf(std::string_view yaml) {
  auto extras = readBattleExtraRules(sectionOf(yaml));
  REQUIRE_MESSAGE(extras, errorOf(extras));
  return std::move(*extras);
}

BattleRules rulesWithExtras(std::string_view yaml) {
  BattleRules rules = originalRules();
  rules.extras = extrasOf(yaml);
  return rules;
}

// The test table with a healing technique and a pack's finisher that can be dodged.
const MoveCatalog& supportCatalog() {
  static const MoveCatalog catalog = [] {
    const dwe::assets::MoveTable table = testMoveTable();
    std::vector<dwe::assets::MoveEntry> moves{table.entries().begin(), table.entries().end()};
    dwe::assets::MoveEntry mend = testMove("test:mend", 200, Self, 0, 10, 0, 3, 0, 0, 0);
    mend.added.support = dwe::assets::MoveSupport{.healPercent = 50, .offense = 10};
    mend.added.effect = "muscle_charge";
    moves.push_back(mend);
    dwe::assets::MoveEntry strike = testMove("test:strike", 201, Ranged, 90, 40, Near, 2);
    strike.added.finisher = true;
    strike.added.dodgeable = true;
    moves.push_back(strike);
    auto built = MoveCatalog::build(dwe::assets::MoveTable{std::move(moves)}, originalRules());
    REQUIRE_MESSAGE(built, errorOf(built));
    return std::move(*built);
  }();
  return catalog;
}

constexpr std::string_view WildRules =
    "wild_evolution: { targets: { foe: foe_plus }, roll: { chance: 100, chance_far: 100 }, "
    "low_hp: { chance: 0 } }\n";

// A strong partner against a weaker wild enemy that may become `foe_plus`.
BattleSetup extrasWildDuel() {
  BattleSetup setup = duel(evenStats(3000, 300), evenStats(600, 100), {"punch"}, {"punch"});
  setup.partner.level = 4;
  Combatant form =
      fighterWith("foe_plus", evenStats(900, 150), {"shot"}, setup.enemies[0].position);
  form.level = 4;
  setup.wildForms.emplace_back(std::move(form));
  return setup;
}

std::int32_t extraEventCount(const BattleEvents& events, EventKind kind) {
  return static_cast<std::int32_t>(std::ranges::count_if(
      events, [kind](const BattleEvent& event) { return event.kind == kind; }));
}

} // namespace

TEST_CASE("the battle extras are off without their blocks") {
  const BattleExtraRules extras = extrasOf("{}\n");
  CHECK_FALSE(extras.critical.on);
  CHECK_FALSE(extras.winStatGain.on);
  CHECK_FALSE(extras.enemyVariety.on);
  CHECK(extras.statScaling.statCap == 0);
  CHECK(winMinimum(extras.winStatGain, 900, 16) == 0);
}

TEST_CASE("the battle extras read each block and refuse bad numbers") {
  const BattleExtraRules extras =
      extrasOf(R"(critical: { chance_percent: 10, damage_percent: 150, burst: [0, 4] }
win_stat_gain: { divisor: 1000, at_least: 1 }
stat_scaling: { stat_cap: 9999, offense_tail: { half: 500, divisor: 2 }, defense_curve: { knee: 999, scale: 1000 } }
enemy_variety: { weak_power_below: 50, repeat_percent: 0, empty_slot_percent: 25, empty_slot_min: 1 }
)");
  CHECK(extras.critical.on);
  CHECK(extras.critical.burst == std::vector<std::int32_t>{0, 4});
  CHECK(extras.statScaling.offenseTailDivisor == 2);
  CHECK(extras.enemyVariety.emptySlotMin == 1);
  CHECK_FALSE(
      readBattleExtraRules(sectionOf("critical: { chance_percent: 150, damage_percent: 150 }\n")));
  CHECK_FALSE(readBattleExtraRules(sectionOf("win_stat_gain: { divisor: 0 }\n")));
  CHECK_FALSE(readBattleExtraRules(sectionOf("bogus: 1\n")));
}

TEST_CASE("a won battle's least gain is a share of the strongest enemy's stat") {
  const WinStatGainRules rule{.on = true, .divisor = 1000, .atLeast = 1};
  CHECK(winMinimum(rule, 900, 16) == 14);
  CHECK(winMinimum(rule, 10, 10) == 1);
}

TEST_CASE("stat scaling continues the offense past the cap and curves a defense past its knee") {
  const BattleRules& original = originalRules();
  CHECK(ordinaryPower(original, 100, 1500, 500) == 200);
  CHECK(ordinaryPower(original, 100, 900, 1999) == 0);
  const BattleRules scaled = rulesWithExtras(
      "stat_scaling: { offense_tail: { half: 500, divisor: 2 }, defense_curve: { knee: 999, scale: 1000 } }\n");
  CHECK(ordinaryPower(scaled, 100, 1500, 500) == 225);
  CHECK(ordinaryPower(scaled, 100, 900, 1999) == 40);
  CHECK(ordinaryPower(scaled, 100, 600, 500) == ordinaryPower(original, 100, 600, 500));
}

TEST_CASE("a stat cap past 999 replaces the battle's") {
  BattleRules rules = originalRules();
  rules.extras = extrasOf("stat_scaling: { stat_cap: 9999 }\n");
  CHECK(rules.extras.statScaling.statCap == 9999);
}

TEST_CASE("critical hits only happen with the critical block") {
  const BattleSetup setup = duel(evenStats(2000, 300), evenStats(2000, 300), {"punch"});
  Battle plain = startBattle(setup, 5);
  CHECK(extraEventCount(runToEnd(plain, 3000), EventKind::CriticalHit) == 0);
  const BattleRules critical =
      rulesWithExtras("critical: { chance_percent: 100, damage_percent: 200, burst: [0] }\n");
  Battle always = startBattle(setup, 5, critical);
  CHECK(extraEventCount(runToEnd(always, 3000), EventKind::CriticalHit) > 0);
}

TEST_CASE("the won bits block scales a victory's bits") {
  const BattleSetup setup = duel(evenStats(400, 300), evenStats(40, 20));
  Battle plain = startBattle(setup, 7);
  runToEnd(plain);
  REQUIRE(resultOf(plain).bits == 50);
  const BattleRules more = rulesWithExtras("won_bits: { percent: 150 }\n");
  Battle scaled = startBattle(setup, 7, more);
  runToEnd(scaled);
  CHECK(resultOf(scaled).bits == 75);
  BattleSetup perked = setup;
  perked.partner.wonBitsPercent = 20;
  Battle more20 = startBattle(perked, 7, more);
  runToEnd(more20);
  CHECK(resultOf(more20).bits == 90);
  CHECK(extrasOf("{}\n").wonBits.percent == 100);
  CHECK_FALSE(readBattleExtraRules(sectionOf("won_bits: { percent: -1 }\n")));
}

TEST_CASE("the battle bits option multiplies a victory's bits after won_bits") {
  BattleSetup setup = duel(evenStats(400, 300), evenStats(40, 20));
  setup.bitsMultiplier = 3;
  Battle tripled = startBattle(setup, 7);
  runToEnd(tripled);
  CHECK(resultOf(tripled).bits == 150);
  const BattleRules more = rulesWithExtras("won_bits: { percent: 150 }\n");
  Battle scaled = startBattle(setup, 7, more);
  runToEnd(scaled);
  CHECK(resultOf(scaled).bits == 225);
  setup.bitsMultiplier = 5;
  setup.enemies.front().bits = std::numeric_limits<std::int32_t>::max();
  const BattleRules most = rulesWithExtras("won_bits: { percent: 1000 }\n");
  Battle huge = startBattle(setup, 7, most);
  runToEnd(huge);
  CHECK(resultOf(huge).bits == std::numeric_limits<std::int32_t>::max());
}

TEST_CASE("an empty extras section plays the same battle as the original's") {
  const BattleSetup setup = duel(evenStats(800, 150), evenStats(800, 150), {"punch", "shot"});
  Battle plain = startBattle(setup, 11);
  const BattleRules empty = rulesWithExtras("{}\n");
  Battle extras = startBattle(setup, 11, empty);
  const BattleEvents a = runToEnd(plain, 4000);
  const BattleEvents b = runToEnd(extras, 4000);
  REQUIRE(a.size() == b.size());
  CHECK(std::ranges::equal(a, b, [](const BattleEvent& x, const BattleEvent& y) {
    return x.kind == y.kind && x.fighter == y.fighter && x.amount == y.amount;
  }));
}

TEST_CASE("a support technique of the move table heals and raises its user") {
  const MoveCatalog& catalog = supportCatalog();
  const BattleMove& mend = catalog.at(refOf(catalog, "test:mend"));
  REQUIRE(mend.added.heal.has_value());
  CHECK(mend.added.heal->percent == 50);
  REQUIRE(mend.buff.has_value());
  CHECK(mend.added.effect == "muscle_charge");
  BattleSetup setup = duel(evenStats(1000, 200), evenStats(1000, 50), {"test:mend"});
  setup.partner.hp = 300;
  auto battle = Battle::start(setup, originalRules(), catalog, originalStrategies(), 3);
  REQUIRE_MESSAGE(battle, errorOf(battle));
  const BattleEvents events = runToEnd(*battle, 400);
  const auto healed = std::ranges::find_if(events, [](const BattleEvent& event) {
    return event.kind == EventKind::HpRestored && event.fighter == PartnerId;
  });
  REQUIRE(healed != events.end());
  CHECK(healed->amount == 500);
}

TEST_CASE("a pack's finisher is one by its own flag and may be dodgeable") {
  const MoveCatalog& catalog = supportCatalog();
  const BattleMove& strike = catalog.at(refOf(catalog, "test:strike"));
  CHECK(strike.finisher);
  CHECK(strike.added.dodgeable);
  CHECK(strike.added.effect == "test:strike");
  CHECK_FALSE(catalog.at(refOf(catalog, "big_finish")).added.dodgeable);
}

TEST_CASE("enemy variety lowers a weak move used last and waiting") {
  const EnemyVarietyRules variety{.on = true,
                                  .weakPowerBelow = 50,
                                  .repeatPercent = 0,
                                  .emptySlotPercent = 25,
                                  .emptySlotMin = 1};
  Fighter self;
  self.moves = {refOf(testCatalog(), "punch"), refOf(testCatalog(), "shot"), std::nullopt,
                std::nullopt, std::nullopt};
  self.lastMove = refOf(testCatalog(), "punch");
  std::array<std::int32_t, EquippedSlots> weights{10, 10, 2, 0, 0};
  varyWeights(variety, testCatalog(), self, weights);
  CHECK(weights == std::array<std::int32_t, EquippedSlots>{0, 10, 1, 0, 0});
  std::array<std::int32_t, EquippedSlots> unchanged{10, 10, 2, 0, 0};
  varyWeights(EnemyVarietyRules{}, testCatalog(), self, unchanged);
  CHECK(unchanged == std::array<std::int32_t, EquippedSlots>{10, 10, 2, 0, 0});
}

TEST_CASE("an added specialty's techniques take its spark and its chart row") {
  BattleRules rules = originalRules();
  rules.affinity.added.push_back({.id = "light",
                                  .nameKey = "test.light",
                                  .icon = "/ui/test/light.png",
                                  .spark = 2,
                                  .techniques = {"test:glow"},
                                  .attack = {},
                                  .defense = {}});
  CHECK(sparkKindOf(rules.affinity, 3) == 3);
  CHECK(sparkKindOf(rules.affinity, 7) == 2);
  CHECK(sparkKindOf(rules.affinity, 8) == 8);
  REQUIRE(addedSpecialtyOf(rules.affinity, 7) != nullptr);
  CHECK(addedSpecialtyOf(rules.affinity, 7)->icon == "/ui/test/light.png");
  CHECK(addedSpecialtyOf(rules.affinity, 6) == nullptr);
}

TEST_CASE("wild evolution reads its targets and refuses a change after the freeze") {
  const BattleExtraRules extras = extrasOf(
      "wild_evolution: { targets: { foe: foe_plus, other: { into: other_plus, moves: [shot] } }, "
      "roll: { chance: 20 }, stat_percent: { 4: 150 }, freeze_frames: 40 }\n");
  REQUIRE(extras.wildEvolution.on);
  CHECK(extras.wildEvolution.targets.at("foe").species == "foe_plus");
  CHECK(extras.wildEvolution.targets.at("other").moves == std::vector<std::string>{"shot"});
  CHECK(extras.wildEvolution.chance == 20);
  CHECK(wildStatPercent(extras.wildEvolution, 4) == 150);
  CHECK(wildStatPercent(extras.wildEvolution, 5) == 100);
  CHECK_FALSE(extrasOf("{}\n").wildEvolution.on);
  CHECK_FALSE(readBattleExtraRules(sectionOf("wild_evolution: { roll: { chance: 10 } }\n")));
  CHECK_FALSE(readBattleExtraRules(
      sectionOf("wild_evolution: { targets: { foe: a }, freeze_frames: 10, change_frame: 20 }\n")));
}

TEST_CASE("a wild form is a stronger level with the species' techniques") {
  const Combatant enemy = fighterWith("foe", evenStats(600, 100), {"punch"}, {.x = 0, .z = 600});
  dwe::assets::DigimonRow row;
  row.id = "foe_plus";
  row.level = 4;
  row.moves.at(0) = "punch";
  row.moves.at(1) = "aqua_magic";
  row.moves.at(2) = "shot";
  const std::optional<Combatant> form =
      wildFormOf(enemy, row, {.species = "foe_plus", .moves = {}}, testCatalog(), 150, 999);
  REQUIRE(form.has_value());
  CHECK(form->moves.at(0) == "punch");
  CHECK(form->moves.at(1) == "shot");
  CHECK(form->stats.maxHp == 900);
  CHECK(form->stats.offense == 150);
  CHECK(form->hp == 900);
  CHECK(form->position.z == 600);
  row.level = 3;
  CHECK_FALSE(wildFormOf(enemy, row, {}, testCatalog(), 150, 999).has_value());
}

TEST_CASE("a weaker wild enemy evolves once when its rule and its form are there") {
  const BattleRules rules = rulesWithExtras(WildRules);
  Battle battle = startBattle(extrasWildDuel(), 7, rules);
  const BattleEvents events = runToEnd(battle);
  CHECK(extraEventCount(events, EventKind::WildEvolutionStarted) == 1);
  CHECK(extraEventCount(events, EventKind::WildEvolved) == 1);
  const BattleResult& result = resultOf(battle);
  REQUIRE(result.wildEvolved.has_value());
  CHECK(result.wildEvolved->first == "foe");
  CHECK(result.wildEvolved->second == "foe_plus");
}

TEST_CASE("without the rule a wild form changes nothing") {
  BattleSetup plain = extrasWildDuel();
  plain.wildForms.clear();
  Battle a = startBattle(plain, 7);
  Battle b = startBattle(extrasWildDuel(), 7);
  const BattleEvents first = runToEnd(a);
  const BattleEvents second = runToEnd(b);
  CHECK(extraEventCount(second, EventKind::WildEvolved) == 0);
  REQUIRE(first.size() == second.size());
  CHECK(std::ranges::equal(first, second, [](const BattleEvent& x, const BattleEvent& y) {
    return x.kind == y.kind && x.fighter == y.fighter && x.amount == y.amount;
  }));
  CHECK_FALSE(resultOf(b).wildEvolved.has_value());
}

TEST_CASE("the damage arrows read the affinity sum against the even one") {
  CHECK(advantageOf(30, 30) == 0);
  CHECK(advantageOf(39, 30) == 0);
  CHECK(advantageOf(40, 30) == 1);
  CHECK(advantageOf(50, 30) == 2);
  CHECK(advantageOf(25, 30) == 0);
  CHECK(advantageOf(24, 30) == -1);
  CHECK(advantageOf(15, 30) == -1);
  CHECK(advantageOf(14, 30) == -2);
  CHECK(advantageOf(50, 0) == 0);
  const AffinityRules& affinity = originalRules().affinity;
  const std::array<std::optional<std::int32_t>, 3> specials{1, std::nullopt, std::nullopt};
  CHECK(affinitySum(affinity, 1, specials) ==
        affinityOf(affinity, 1, 1) + (2 * affinity.emptySlot));
}
