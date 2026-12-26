#include "ActionPhrases.hpp"

#include <CardDuelRules.hpp>
#include <CardDuelState.hpp>

#include <algorithm>
#include <array>

namespace dwe::game::card_duel {

namespace {

using enum ActionKind;
using enum ValueForm;

constexpr std::int32_t WholeHand = static_cast<std::int32_t>(HandSize);
// The fewest point cards that no duel lets a player pass.
constexpr std::int32_t AllPoints = 8;

enum class Asks : std::uint8_t { Anything, Exactly, AtLeast };

// Which number a row stands for.
struct RowNumber {
  Asks asks = Asks::Anything;
  std::int32_t value = 0;
};

constexpr RowNumber Is(std::int32_t value) {
  return {.asks = Asks::Exactly, .value = value};
}
constexpr RowNumber From(std::int32_t value) {
  return {.asks = Asks::AtLeast, .value = value};
}

// The word a phrase shows the number with.
enum class Shows : std::uint8_t { Nothing, Value, Count, Colour, Attack, EveryAttack };

struct ActionRow {
  ActionKind kind;
  ValueForm form;
  RowNumber number;
  EffectSource source;
  std::string_view key;
  Shows shows = Shows::Nothing;
};

constexpr EffectSource NoSource = EffectSource::Constant;

constexpr auto ActionRows = std::to_array<ActionRow>({
    {SetOwnAttacks, Plus, {}, NoSource, "attack.own.plus", Shows::Value},
    {SetOwnAttacks, Minus, {}, NoSource, "attack.own.minus", Shows::Value},
    {SetOwnAttacks, Times, Is(2), NoSource, "attack.own.double"},
    {SetOwnAttacks, Times, Is(3), NoSource, "attack.own.triple"},
    {SetOwnAttacks, Divided, Is(2), NoSource, "attack.own.half"},
    {SetOwnAttacks, Constant, Is(0), NoSource, "attack.own.zero"},
    {SetOwnAttacks, Source, {}, EffectSource::OwnHp, "attack.own.as_hp"},
    {SetOwnAttacks, PlusSource, {}, EffectSource::OwnHp, "attack.own.plus_hp"},
    {SetOwnAttacks,
     PlusSourceTimes,
     {},
     EffectSource::OwnHandCount,
     "attack.own.plus_hand",
     Shows::Value},
    {SetOwnAttacks,
     PlusSourceTimes,
     {},
     EffectSource::OwnPointCards,
     "attack.own.plus_points",
     Shows::Value},
    {SetFoeAttacks, Minus, {}, NoSource, "attack.foe.minus", Shows::Value},
    {SetFoeAttacks, Times, Is(2), NoSource, "attack.foe.double"},
    {SetFoeAttacks, Divided, Is(2), NoSource, "attack.foe.half"},
    {SetFoeAttacks, Constant, Is(0), NoSource, "attack.foe.zero"},
    {SetFoeAttacks, Constant, {}, NoSource, "attack.foe.becomes", Shows::Value},
    {SetOwnCircle, Plus, {}, NoSource, "sign.own.plus", Shows::Value},
    {SetOwnCircle, Times, Is(2), NoSource, "sign.own.double"},
    {SetOwnCircle, Constant, Is(0), NoSource, "sign.own.zero"},
    {SetOwnCircle, Source, {}, EffectSource::OwnHp, "sign.own.as_hp"},
    {SetFoeCircle, Constant, Is(0), NoSource, "sign.foe.zero"},
    {SetOwnHp, Plus, {}, NoSource, "hp.own.plus", Shows::Value},
    {SetOwnHp, Divided, Is(2), NoSource, "hp.own.half"},
    {SetOwnHp, Constant, {}, NoSource, "hp.own.becomes", Shows::Value},
    {SetOwnHp, Source, {}, EffectSource::FoeHp, "hp.own.as_foe"},
    {SetOwnHp,
     PlusSourceTimes,
     {},
     EffectSource::OwnPointCards,
     "hp.own.plus_points",
     Shows::Value},
    {SetFoeHp, Plus, {}, NoSource, "hp.foe.plus", Shows::Value},
    {SetFoeHp, Times, Is(2), NoSource, "hp.foe.double"},
    {SetFoeHp, Divided, Is(2), NoSource, "hp.foe.half"},
    {SetFoeHp, Constant, {}, NoSource, "hp.foe.becomes", Shows::Value},
    {SetFoeHp, Source, {}, EffectSource::OwnHp, "hp.foe.as_own"},
    {SetOwnSpecialty, Constant, {}, NoSource, "colour.own", Shows::Colour},
    {SetFoeSpecialty, Constant, {}, NoSource, "colour.foe", Shows::Colour},
    {SetFoeSpecialty, Source, {}, EffectSource::OwnSpecialty, "colour.foe_as_own"},
    {ForceOwnAttack, Constant, {}, NoSource, "use.own", Shows::Attack},
    {ForceFoeAttack, Constant, {}, NoSource, "use.foe", Shows::Attack},
    {DiscardOwnHand, Constant, From(WholeHand), NoSource, "hand.own.discard_all"},
    {DiscardOwnHand, Constant, {}, NoSource, "hand.own.discard", Shows::Count},
    {DiscardFoeHand, Constant, From(WholeHand), NoSource, "hand.foe.discard_all"},
    {DiscardFoeHand, Constant, {}, NoSource, "hand.foe.discard", Shows::Count},
    {ReturnOwnHand, Constant, From(WholeHand), NoSource, "hand.own.return_all"},
    {MillOwnDeck, Constant, {}, NoSource, "deck.own.discard", Shows::Count},
    {MillFoeDeck, Constant, {}, NoSource, "deck.foe.discard", Shows::Count},
    {RecoverOwnDiscard, Constant, {}, NoSource, "deck.own.recover", Shows::Count},
    {ShuffleOwnDeck, Constant, {}, NoSource, "deck.own.shuffle"},
    {DiscardOwnPoints, Constant, From(AllPoints), NoSource, "points.own.discard_all"},
    {DiscardOwnPoints, Constant, {}, NoSource, "points.own.discard", Shows::Count},
    {DiscardFoePoints, Constant, From(AllPoints), NoSource, "points.foe.discard_all"},
    {DiscardFoePoints, Constant, {}, NoSource, "points.foe.discard", Shows::Count},
    {VoidFoeCreatureSupport, Constant, {}, NoSource, "support.void_creature"},
    {VoidFoeSupport, Constant, {}, NoSource, "support.void_all"},
    {DrawPartner, Constant, {}, NoSource, "draw.partner"},
    {DrawOwn, Constant, From(WholeHand), NoSource, "draw.full", Shows::Count},
    {DrawOwn, Constant, {}, NoSource, "draw.cards", Shows::Count},
    {ShiftFoeAttack, Constant, {}, NoSource, "use.foe_next", Shows::EveryAttack},
    {Revive, Constant, {}, NoSource, "battle.revive", Shows::Value},
    {EatUp, Constant, {}, NoSource, "battle.eat_up"},
    {Counter, Constant, {}, NoSource, "battle.counter"},
    {FirstAttack, Constant, {}, NoSource, "battle.first"},
});

// The same change to both players, by its own half.
constexpr auto BothRows = std::to_array<ActionRow>({
    {SetOwnAttacks, Plus, {}, NoSource, "attack.both.plus", Shows::Value},
    {SetOwnAttacks, Minus, {}, NoSource, "attack.both.minus", Shows::Value},
    {SetOwnAttacks, Constant, Is(0), NoSource, "attack.both.zero"},
    {SetOwnHp, Divided, Is(2), NoSource, "hp.both.half"},
    {SetOwnHp, Constant, {}, NoSource, "hp.both.becomes", Shows::Value},
    {SetOwnSpecialty, Constant, {}, NoSource, "colour.both", Shows::Colour},
    {ForceOwnAttack, Constant, {}, NoSource, "use.both", Shows::Attack},
    {DiscardOwnHand, Constant, From(WholeHand), NoSource, "hand.both.discard_all"},
    {MillOwnDeck, Constant, {}, NoSource, "deck.both.discard", Shows::Count},
});

bool fits(const RowNumber& number, std::int32_t value) {
  switch (number.asks) {
  case Asks::Exactly:
    return value == number.value;
  case Asks::AtLeast:
    return value >= number.value;
  case Asks::Anything:
    return true;
  }
  return false;
}

std::vector<EffectWord> wordsOf(Shows shows, std::int32_t number) {
  switch (shows) {
  case Shows::Value:
    return {{.name = "value", .kind = EffectWordKind::Number, .value = number}};
  case Shows::Count:
    return {{.name = "count", .kind = EffectWordKind::Number, .value = number}};
  case Shows::Colour:
    return {{.name = "colour", .kind = EffectWordKind::Colour, .value = number}};
  case Shows::Attack:
    return {{.name = "attack", .kind = EffectWordKind::Attack, .value = number}};
  case Shows::EveryAttack:
    return {{.name = "first", .kind = EffectWordKind::Attack, .value = 0},
            {.name = "second", .kind = EffectWordKind::Attack, .value = 1},
            {.name = "third", .kind = EffectWordKind::Attack, .value = 2}};
  case Shows::Nothing:
    break;
  }
  return {};
}

std::optional<EffectPhrase> rowPhrase(std::span<const ActionRow> rows, const ActionShape& action) {
  const ValueShape& value = action.value;
  const auto row = std::ranges::find_if(rows, [&](const ActionRow& candidate) {
    return candidate.kind == action.kind && candidate.form == value.form &&
           candidate.source == value.source && fits(candidate.number, value.number);
  });
  if (row == rows.end()) {
    return std::nullopt;
  }
  return EffectPhrase{.key = row->key, .words = wordsOf(row->shows, value.number)};
}

// How many actions past the own circle's: a player's three attacks, own and foe in turns.
std::int32_t pastCircle(ActionKind kind) {
  return static_cast<std::uint8_t>(kind) - static_cast<std::uint8_t>(SetOwnCircle);
}

EffectWord signWord(std::string_view name, ActionKind kind) {
  return {.name = name, .kind = EffectWordKind::Attack, .value = pastCircle(kind) / 2};
}

// One of a player's three attacks: the phrase of its circle, and which one it is.
std::optional<EffectPhrase> signPhrase(const ActionShape& action) {
  const ActionShape circle{.kind = pastCircle(action.kind) % 2 == 0 ? SetOwnCircle : SetFoeCircle,
                           .value = action.value};
  auto phrase = rowPhrase(ActionRows, circle);
  if (phrase) {
    phrase->words.push_back(signWord("attack", action.kind));
  }
  return phrase;
}

std::optional<EffectPhrase> actionPhrase(const ActionShape& action) {
  if (action.kind >= SetOwnCircle && action.kind <= SetFoeCross) {
    return signPhrase(action);
  }
  return rowPhrase(ActionRows, action);
}

std::optional<EffectPhrase> bothPhrase(const ActionShape& own, const ActionShape& foe) {
  const auto twin = static_cast<ActionKind>(static_cast<std::uint8_t>(own.kind) + 1);
  if (foe.kind != twin || foe.value != own.value) {
    return std::nullopt;
  }
  return rowPhrase(BothRows, own);
}

constexpr ValueShape from(EffectSource source) {
  return {.form = Source, .source = source};
}
constexpr ValueShape times(EffectSource source) {
  return {.form = TimesSource, .source = source};
}

bool keepsFirst(std::span<const ActionShape> actions, EffectSource source) {
  return actions[0] == ActionShape{.kind = SetRegister, .value = from(source)};
}

std::optional<EffectPhrase> zeroSigns(const ActionShape& first, const ActionShape& second) {
  const ValueShape zero;
  const auto isOwnSign = [&](const ActionShape& action) {
    return (action.kind == SetOwnCircle || action.kind == SetOwnTriangle ||
            action.kind == SetOwnCross) &&
           action.value == zero;
  };
  if (!isOwnSign(first) || !isOwnSign(second)) {
    return std::nullopt;
  }
  return EffectPhrase{.key = "sign.own.zero_two",
                      .words = {signWord("first", first.kind), signWord("second", second.kind)}};
}

EffectPhrase takenAnd(std::string_view key, const ActionShape& taken, std::string_view name,
                      const ActionShape& other) {
  return {.key = key,
          .words = {{.name = "count", .kind = EffectWordKind::Number, .value = taken.value.number},
                    {.name = name, .kind = EffectWordKind::Number, .value = other.value.number}}};
}

// The rival's cards of one pile, together with more of another one or with those the player draws.
std::optional<EffectPhrase> foeDiscards(const ActionShape& first, const ActionShape& second) {
  if (first.value.form != Constant || second.value.form != Constant) {
    return std::nullopt;
  }
  if (first.kind == MillFoeDeck && second.kind == DiscardFoeHand &&
      second.value.number < WholeHand) {
    return takenAnd("deck.foe.discard_and_hand", first, "hand", second);
  }
  if (second.kind == DrawOwn && second.value.number < WholeHand) {
    if (first.kind == MillFoeDeck) {
      return takenAnd("deck.foe.discard_and_draw", first, "draw", second);
    }
    if (first.kind == DiscardFoePoints && first.value.number < AllPoints) {
      return takenAnd("points.foe.discard_and_draw", first, "draw", second);
    }
  }
  if (first.kind == DiscardFoeHand && first.value.number >= WholeHand &&
      second.kind == DiscardFoePoints && second.value.number >= AllPoints) {
    return EffectPhrase{.key = "hand.foe.discard_all_and_points", .words = {}};
  }
  return std::nullopt;
}

bool discardsPoints(const ActionShape& action) {
  return action.kind == DiscardOwnPoints && action.value.form == Constant &&
         action.value.number >= AllPoints;
}

std::optional<EffectPhrase> threePhrase(std::span<const ActionShape> actions) {
  const ActionShape& second = actions[1];
  const ActionShape& third = actions[2];
  const ValueShape kept = from(EffectSource::Register);
  if (keepsFirst(actions, EffectSource::OwnHp) &&
      second == ActionShape{SetOwnHp, from(EffectSource::FoeHp)} &&
      third == ActionShape{SetFoeHp, kept}) {
    return EffectPhrase{.key = "hp.swap", .words = {}};
  }
  if (keepsFirst(actions, EffectSource::FoeSpecialty) &&
      second == ActionShape{SetFoeSpecialty, from(EffectSource::OwnSpecialty)} &&
      third == ActionShape{SetOwnSpecialty, kept}) {
    return EffectPhrase{.key = "colour.swap", .words = {}};
  }
  if (keepsFirst(actions, EffectSource::OwnHandCount) && second.kind == DiscardOwnHand &&
      second.value.number >= WholeHand &&
      third == ActionShape{SetOwnAttacks, times(EffectSource::Register)}) {
    return EffectPhrase{.key = "hand.own.multiply", .words = {}};
  }
  if (keepsFirst(actions, EffectSource::OwnPointCards) && discardsPoints(second)) {
    if (third.kind == SetOwnHp && third.value.form == PlusSourceTimes &&
        third.value.source == EffectSource::Register) {
      return EffectPhrase{.key = "points.own.heal",
                          .words = wordsOf(Shows::Value, third.value.number)};
    }
    if (third == ActionShape{DiscardFoePoints, kept}) {
      return EffectPhrase{.key = "points.own.match", .words = {}};
    }
  }
  if (actions[0] == ActionShape{SetOwnHp, from(EffectSource::FoeHp)} &&
      second == ActionShape{SetOwnAttacks, from(EffectSource::FoeAttackEach)} &&
      third == ActionShape{SetOwnSpecialty, from(EffectSource::FoeSpecialty)}) {
    return EffectPhrase{.key = "copy.foe", .words = {}};
  }
  return std::nullopt;
}

std::optional<EffectPhrase> twoPhrase(const ActionShape& first, const ActionShape& second) {
  if (first == ActionShape{SetOwnAttacks, times(EffectSource::OwnPointCards)} &&
      discardsPoints(second)) {
    return EffectPhrase{.key = "points.own.multiply", .words = {}};
  }
  if (auto phrase = zeroSigns(first, second)) {
    return phrase;
  }
  if (auto phrase = foeDiscards(first, second)) {
    return phrase;
  }
  return bothPhrase(first, second);
}

} // namespace

std::optional<ActionPhrase> phraseOf(std::span<const ActionShape> actions) {
  if (actions.size() >= 3) {
    if (auto phrase = threePhrase(actions)) {
      return ActionPhrase{.phrase = std::move(*phrase), .actions = 3};
    }
  }
  if (actions.size() >= 2) {
    if (auto phrase = twoPhrase(actions[0], actions[1])) {
      return ActionPhrase{.phrase = std::move(*phrase), .actions = 2};
    }
  }
  if (auto phrase = actionPhrase(actions[0])) {
    return ActionPhrase{.phrase = std::move(*phrase), .actions = 1};
  }
  return std::nullopt;
}

} // namespace dwe::game::card_duel
