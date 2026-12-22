#include <CardDuelAi.hpp>

#include <ai/Decisions.hpp>
#include <doctest/doctest.h>

#include <algorithm>
#include <initializer_list>
#include <set>
#include <utility>

#include "support/DuelFixture.hpp"

namespace {

using namespace dwe::game::card_duel;
using namespace dwe::game::card_duel::test;
namespace ai = dwe::game::card_duel::ai;

enum : CardId { Boost = FirstOption, Dud, Brute = 60 };
constexpr CardId FreeCard = FirstEvolveCard + static_cast<CardId>(EvolveEffect::Free);
constexpr CardId DevolveCard = FirstEvolveCard + static_cast<CardId>(EvolveEffect::Devolve);
constexpr CardId AlwaysCard = FirstEvolveCard + static_cast<CardId>(EvolveEffect::Always);

std::vector<CardDef> aiCards() {
  return {option(Boost, script({action(ActionKind::SetOwnCross, k(900))})),
          option(Dud, script({action(ActionKind::SetRegister, k(1))})),
          creature(Brute, 2, Level::Third, 2000, {800, 700, 600}, 40, 30)};
}

class AiTable : public Table {
public:
  AiTable() : Table(aiCards()) {}

  [[nodiscard]] ai::AiContext ctx(std::uint8_t player = 0) {
    return {.state = state, .self = player, .lists = lists, .random = random};
  }
  void style(std::uint8_t player, CpuStyle value) { state.player(player).style = value; }

  AiCardLists lists;
  dwe::ruleset::Random random{7};
};

TEST_CASE("computer redraw: no creature to place, a first-level one, an evolve card to use") {
  AiTable t;
  t.deck(0, {20, 21, 22, 23, 24, 25, 26, 27, 28, 29});
  t.hand(0, 10, FreeCard);
  CHECK(ai::decideRedraw(t.ctx()));

  t.hand(0, 11, Rookie);
  CHECK_FALSE(ai::decideRedraw(t.ctx()));

  AiTable evolving;
  evolving.deck(0, {20, 21});
  evolving.active(0, 0, Rookie);
  evolving.hand(0, 10, AlwaysCard);
  evolving.hand(0, 11, Second);
  CHECK_FALSE(ai::decideRedraw(evolving.ctx()));
}

TEST_CASE("computer redraw by style: a second-level hand redraws while the deck is long enough") {
  AiTable t;
  t.hand(0, 10, Second);
  t.deck(0, {20, 21, 22, 23, 24, 25, 26, 27, 28});
  CHECK(ai::decideRedraw(t.ctx()));
  t.style(0, {.place = 0, .attack = 0, .redraw = 1, .support = 0});
  CHECK_FALSE(ai::decideRedraw(t.ctx()));

  AiTable empty;
  empty.hand(0, 10, Second);
  CHECK_FALSE(ai::decideRedraw(empty.ctx()));
}

TEST_CASE("computer place: a partner first, else the lowest level, narrowed by the style") {
  AiTable t;
  t.hand(0, 10, Second);
  t.hand(0, 11, Rookie);
  CHECK(ai::choosePlace(t.ctx()) == 11);
  t.state.player(0).partners = {Second};
  CHECK(ai::choosePlace(t.ctx()) == 10);

  AiTable mates;
  mates.hand(0, 10, OtherRookie);
  mates.hand(0, 11, Rookie);
  mates.hand(0, 12, ArmorCard);
  CHECK(ai::choosePlace(mates.ctx()) == 11);
}

TEST_CASE("computer place style 3 leaves the choice to the duel: its first creature") {
  AiTable t;
  t.hand(0, 10, OtherRookie);
  t.hand(0, 11, Rookie);
  t.style(0, {.place = 3, .attack = 0, .redraw = 0, .support = 0});
  CHECK(ai::choosePlace(t.ctx()) == NoCard);
  t.state.phase = Phase::Place;
  DuelAi duellist{t.lists, 1};
  CHECK(duellist.decide(t.state) == Move{.kind = MoveKind::Place, .player = 0, .index = 10});
}

TEST_CASE("computer evolve plan: ready on points, short when no card gives enough") {
  AiTable ready;
  ready.active(0, 0, Rookie);
  ready.points(0, 20, Rookie);
  ready.points(0, 21, Rookie);
  ready.hand(0, 11, Second);
  const EvolvePlan plan = ai::makePlan(ready.ctx());
  CHECK(plan.slots[0].plan == SlotPlan::Ready);
  CHECK(plan.selected == 0);
  CHECK(ai::chooseEvolveTarget(ready.ctx(), plan) == 11);

  AiTable shortOf;
  shortOf.active(0, 0, Rookie);
  shortOf.hand(0, 11, Second);
  shortOf.hand(0, 12, OtherRookie);
  EvolvePlan planned;
  CHECK(ai::planEvolves(shortOf.ctx(), planned) == SlotPlan::Short);
  CHECK(ai::chooseEvolveTarget(shortOf.ctx(), ai::makePlan(shortOf.ctx())) == NoCard);
}

TEST_CASE("computer points card: the target's missing points, then the style's filters") {
  AiTable t;
  t.active(0, 0, Rookie);
  t.hand(0, 11, Second);
  t.hand(0, 12, Pricey);
  const EvolvePlan plan = ai::makePlan(t.ctx());
  CHECK(plan.slots[static_cast<std::size_t>(plan.selected)].card == 11);
  CHECK(ai::choosePointsCard(t.ctx(), plan) == 12);

  AiTable goal;
  goal.active(0, 0, Rookie);
  goal.hand(0, 10, Rookie);
  goal.hand(0, 11, Second);
  goal.hand(0, 12, Pricey);
  CHECK(ai::choosePointsCard(goal.ctx(), EvolvePlan{}) == 12);
  for (const CardRef ref : std::initializer_list<CardRef>{20, 21, 22}) {
    goal.points(0, ref, Rookie);
  }
  CHECK(ai::choosePointsCard(goal.ctx(), EvolvePlan{}) == 11);
}

TEST_CASE("computer evolve card: the free card for its target, a spare copy otherwise") {
  AiTable t;
  t.active(0, 0, Rookie);
  t.hand(0, 13, FreeCard);
  t.hand(0, 11, Second);
  const EvolvePlan plan = ai::makePlan(t.ctx());
  CHECK(ai::chooseEvolveCard(plan) == 13);
  t.zones(0).hand.remove(13);
  t.zones(0).played = 13;
  CHECK(ai::chooseEvolveTarget(t.ctx(), plan) == 11);

  AiTable spare;
  spare.active(0, 0, Rookie);
  spare.hand(0, 13, DevolveCard);
  spare.hand(0, 14, DevolveCard);
  CHECK(ai::chooseEvolveCard(ai::makePlan(spare.ctx())) == 14);
}

TEST_CASE("computer attack: the only attack sure to knock out, or one of the sure ones") {
  AiTable t;
  t.active(0, 0, Second);
  t.active(1, 0, Rookie);
  const auto forecast = ai::forecastBattles(t.state, 0);
  REQUIRE(forecast.has_value());
  CHECK((*forecast)[0].outlook == ai::Outlook::AlwaysWins);
  CHECK((*forecast)[1].outlook == ai::Outlook::Safe);
  CHECK(ai::chooseAttack(t.ctx(), *forecast) == 0);

  AiTable strong;
  strong.active(0, 0, Third);
  strong.active(1, 0, Rookie);
  const auto sure = ai::forecastBattles(strong.state, 0);
  REQUIRE(sure.has_value());
  std::set<std::uint8_t> picked;
  for (int i = 0; i < 50; ++i) {
    picked.insert(ai::chooseAttack(strong.ctx(), *sure));
  }
  CHECK(picked == std::set<std::uint8_t>{0, 1});
}

TEST_CASE("computer support: the card that knocks out, or the deck when every card loses") {
  AiTable t;
  t.active(0, 0, Rookie);
  t.active(1, 0, Rookie);
  t.hand(0, 10, Boost);
  t.fighter(0).attackChoice = 2;
  const auto forecast = ai::forecastBattles(t.state, 0);
  REQUIRE(forecast.has_value());
  CHECK(ai::chooseSupport(t.ctx(), *forecast) == 10);

  AiTable losing;
  losing.state.turnPlayer = 1;
  losing.active(0, 0, Rookie);
  losing.active(1, 0, Brute);
  losing.hand(0, 10, Dud);
  losing.hand(0, 11, Dud);
  losing.deck(0, {20, 21, 22, 23, 24, 25, 26, 27});
  losing.fighter(0).attackChoice = 0;
  const auto lost = ai::forecastBattles(losing.state, 0);
  REQUIRE(lost.has_value());
  CHECK(ai::chooseSupport(losing.ctx(), *lost) == ai::DeckTop);
}

DuelSide aiSide(std::uint64_t seed, std::uint8_t player) {
  constexpr std::array<CardId, 12> Pool{Rookie, OtherRookie, Second, Third,    Pricey,     Rookie,
                                        Boost,  Dud,         Second, FreeCard, AlwaysCard, Brute};
  DuelSide side;
  for (std::size_t i = 0; i < DeckSize; ++i) {
    side.deck[i] = Pool[(i * 7U + seed + player) % Pool.size()];
  }
  const auto style = static_cast<std::uint8_t>((seed + player) % 4U);
  side.style = {.place = style, .attack = style, .redraw = style, .support = style};
  return side;
}

Duel computerDuel(const CardDuelData& data, const AiCardLists& lists, std::uint64_t seed,
                  std::array<AiSkill, 2> skills) {
  DuelSetup setup;
  setup.seed = seed;
  setup.sides = {aiSide(seed, 0), aiSide(seed, 1)};
  auto duel = Duel::start(data, setup);
  REQUIRE(duel.has_value());
  std::array<DuelAi, 2> duellists{DuelAi{lists, seed * 2U, skills[0]},
                                  DuelAi{lists, (seed * 2U) + 1U, skills[1]}};
  for (int step = 0; step < 5000 && !duel->over(); ++step) {
    REQUIRE(duel->apply(duellists[duel->pending().player].decide(*duel)).has_value());
  }
  REQUIRE(duel->over());
  auto replayed = Duel::replay(data, setup, duel->moves());
  REQUIRE(replayed.has_value());
  CHECK(replayed->state().winner == duel->state().winner);
  return *std::move(duel);
}

AiCardLists testLists() {
  return {.voiding = {},
          .pileEffect = {Boost},
          .revive = {},
          .recovery = {Dud},
          .pileEffectMinDiscard = {{Boost, 8}}};
}

TEST_CASE(
    "two computer duellists finish their duels with legal moves, the same for the same seed") {
  const CardDuelData data = makeData(aiCards());
  const AiCardLists lists = testLists();
  for (std::uint64_t seed = 1; seed <= 12; ++seed) {
    for (const AiSkill skill : AiSkillTiers) {
      INFO("seed ", seed, " mistakes ", static_cast<int>(skill.mistakePercent));
      const Duel first = computerDuel(data, lists, seed, {skill, skill});
      const Duel second = computerDuel(data, lists, seed, {skill, skill});
      CHECK(std::ranges::equal(first.moves(), second.moves()));
    }
  }
}

TEST_CASE("the duellist that plays its styles beats random moves most of the time") {
  const CardDuelData data = makeData(aiCards());
  const AiCardLists lists = testLists();
  int styledWins = 0;
  for (std::uint64_t seed = 1; seed <= 40; ++seed) {
    const Duel duel = computerDuel(data, lists, seed, {AiSkillTiers[2], AiSkillTiers[0]});
    styledWins += duel.state().winner == 0 ? 1 : 0;
  }
  CHECK(styledWins >= 30);
}

} // namespace
