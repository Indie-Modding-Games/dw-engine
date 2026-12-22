#pragma once

#include <CardDuel.hpp>
#include <CardDuelEffects.hpp>

#include <rules/Zones.hpp>

#include <array>
#include <initializer_list>
#include <vector>

// Small authored cards and tables for the rules tests; no disc data.
namespace dwe::game::card_duel::test {

inline constexpr CardId Rookie = 0;
inline constexpr CardId Second = 1;
inline constexpr CardId Third = 2;
inline constexpr CardId OtherRookie = 3;
inline constexpr CardId ArmorCard = 4;
inline constexpr CardId Pricey = 5;
inline constexpr CardId FirstOption = 100;
inline constexpr CardId FirstEvolveCard = 200;

inline CardDef creature(CardId id, std::uint8_t specialty, Level level, std::int16_t hp,
                        std::array<std::int16_t, AttackCount> attacks, std::int16_t cost = 0,
                        std::int16_t points = 10, std::uint8_t cross = 0) {
  return {.id = id,
          .kind = CardKind::Creature,
          .rewardRank = 0,
          .creature = {.specialty = specialty,
                       .level = level,
                       .evolveCost = cost,
                       .pointValue = points,
                       .hp = hp,
                       .attacks = attacks,
                       .crossEffect = cross},
          .support = {},
          .evolve = EvolveEffect::PlusPoints};
}

inline CardDef option(CardId id, EffectScript script) {
  return {.id = id,
          .kind = CardKind::Option,
          .rewardRank = 0,
          .creature = {},
          .support = std::move(script),
          .evolve = EvolveEffect::PlusPoints};
}

inline CardDef evolveCard(EvolveEffect effect) {
  return {.id = static_cast<CardId>(FirstEvolveCard + static_cast<CardId>(effect)),
          .kind = CardKind::Evolve,
          .rewardRank = 0,
          .creature = {},
          .support = {},
          .evolve = effect};
}

inline EffectOperand k(std::int16_t value) {
  return {.source = 0, .value = value};
}
inline EffectOperand from(EffectSource source) {
  return {.source = static_cast<std::uint8_t>(source), .value = 0};
}
inline std::uint8_t op(EffectOp value) {
  return static_cast<std::uint8_t>(value);
}

// The action `kind` with the value (c op1 b) op0 a.
inline EffectAction action(ActionKind kind, EffectOperand a, EffectOperand b = k(0),
                           EffectOperand c = k(0), std::array<std::uint8_t, ActionOps> ops = {}) {
  return {.kind = static_cast<std::uint8_t>(kind), .operands = {a, b, c}, .ops = ops};
}

// The condition `left compare right` on single values.
inline EffectCondition condition(EffectOperand left, EffectCompare compare, EffectOperand right) {
  return {.operands = {left, k(0), k(0), right, k(0), k(0)},
          .ops = {},
          .compare = static_cast<std::uint8_t>(compare)};
}

inline EffectScript script(std::vector<EffectAction> actions,
                           std::vector<EffectCondition> conditions = {},
                           std::uint8_t priority = 2) {
  return {.priority = priority, .conditions = std::move(conditions), .actions = std::move(actions)};
}

// The base card set: one line of three levels of specialty 0, a rookie of specialty 1, an armor
// card, a costly second level and every evolve card; tests add their option cards.
inline std::vector<CardDef> baseCards() {
  std::vector<CardDef> cards{
      creature(Rookie, 0, Level::First, 500, {300, 200, 100}, 0, 10),
      creature(Second, 0, Level::Second, 1000, {600, 400, 200}, 20, 20),
      creature(Third, 0, Level::Third, 1500, {900, 600, 300}, 30, 30),
      creature(OtherRookie, 1, Level::First, 400, {200, 200, 200}, 0, 10),
      creature(ArmorCard, 0, Level::Armor, 800, {500, 300, 100}, 0, 10),
      creature(Pricey, 0, Level::Second, 1200, {700, 500, 300}, 80, 40),
  };
  for (std::uint8_t effect = 0; effect < EvolveEffectCount; ++effect) {
    cards.push_back(evolveCard(static_cast<EvolveEffect>(effect)));
  }
  return cards;
}

inline CardDuelData makeData(std::vector<CardDef> extra = {}) {
  std::vector<CardDef> cards = baseCards();
  for (CardDef& card : extra) {
    cards.push_back(std::move(card));
  }
  return CardDuelData{std::move(cards), {}, {}};
}

// A duel state set up by hand: each player's deck positions hold the given card ids (the rest
// Rookie) and every zone starts empty.
class Table {
public:
  explicit Table(std::vector<CardDef> extra = {}) : data_(makeData(std::move(extra))) {
    for (std::uint8_t p = 0; p < 2; ++p) {
      PlayerState& player = state.player(p);
      player.zones.deck = CardRow{DeckSize};
      player.zones.points = CardRow{state.rules.pointSlots};
      for (std::size_t i = 0; i < DeckSize; ++i) {
        setCard(p, static_cast<CardRef>(i), Rookie);
      }
    }
  }
  Table(const Table&) = delete;
  Table& operator=(const Table&) = delete;

  void setCard(std::uint8_t player, CardRef ref, CardId id) {
    state.player(player).deck[static_cast<std::size_t>(ref)] = id;
    state.player(player).cards[static_cast<std::size_t>(ref)] = data_.card(id);
  }
  // Puts card `id` at deck position `ref` on top of the stack and makes it the active creature.
  void active(std::uint8_t player, CardRef ref, CardId id) {
    setCard(player, ref, id);
    placeActive(state, player, ref);
  }
  void hand(std::uint8_t player, CardRef ref, CardId id) {
    setCard(player, ref, id);
    state.player(player).zones.hand.addToFirstFree(ref);
  }
  void deck(std::uint8_t player, std::initializer_list<CardRef> refs) {
    for (const CardRef ref : refs) {
      state.player(player).zones.deck.putOnTop(ref);
    }
  }
  void played(std::uint8_t player, CardRef ref, CardId id) {
    setCard(player, ref, id);
    state.player(player).zones.played = ref;
  }
  void points(std::uint8_t player, CardRef ref, CardId id) {
    setCard(player, ref, id);
    state.player(player).zones.points.putOnTop(ref);
  }
  [[nodiscard]] Fighter& fighter(std::uint8_t player) { return state.player(player).fighter; }
  [[nodiscard]] PlayerZones& zones(std::uint8_t player) { return state.player(player).zones; }
  [[nodiscard]] EffectRun run(bool quiet = false) {
    return {.state = state, .events = &events, .quiet = quiet};
  }

  DuelState state;
  DuelEvents events;

private:
  CardDuelData data_;
};

inline std::size_t cardsOf(const PlayerState& player) {
  const PlayerZones& z = player.zones;
  return z.deck.count() + z.discard.count() + z.hand.count() + z.points.count() + z.stack.count() +
         (z.played == NoCard ? 0U : 1U);
}

} // namespace dwe::game::card_duel::test
