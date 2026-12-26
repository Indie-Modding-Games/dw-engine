#include "ConditionPhrases.hpp"

#include <algorithm>
#include <array>

namespace dwe::game::card_duel {

namespace {

using enum EffectCompare;

struct NumberRow {
  EffectSource left;
  EffectCompare compare;
  std::string_view key;
  EffectWord word;
};

constexpr EffectWord ValueWord{.name = "value"};
constexpr EffectWord CountWord{.name = "count"};
constexpr EffectWord ColourWord{.name = "colour", .kind = EffectWordKind::Colour};
constexpr EffectWord AttackWord{.name = "attack", .kind = EffectWordKind::Attack};
constexpr EffectWord LevelWord{.name = "level", .kind = EffectWordKind::Level};

constexpr auto NumberRows = std::to_array<NumberRow>({
    {EffectSource::OwnSpecialty, Equal, "if.colour.own", ColourWord},
    {EffectSource::FoeSpecialty, Equal, "if.colour.foe", ColourWord},
    {EffectSource::FoeSpecialty, NotEqual, "if.colour.foe_not", ColourWord},
    {EffectSource::OwnLevel, Equal, "if.level.own", LevelWord},
    {EffectSource::FoeLevel, Equal, "if.level.foe", LevelWord},
    {EffectSource::OwnHp, LessEqual, "if.hp.own_at_most", ValueWord},
    {EffectSource::FoeHp, GreaterEqual, "if.hp.foe_at_least", ValueWord},
    {EffectSource::OwnHandCount, LessEqual, "if.hand.own_at_most", CountWord},
    {EffectSource::OwnHandCount, GreaterEqual, "if.hand.own_at_least", CountWord},
    {EffectSource::FoePointCards, GreaterEqual, "if.points.foe_at_least", CountWord},
    {EffectSource::FoeDeckCount, GreaterEqual, "if.deck.foe_at_least", CountWord},
    {EffectSource::OwnUsedAttack, Equal, "if.use.own", AttackWord},
    {EffectSource::FoeUsedAttack, Equal, "if.use.foe", AttackWord},
    {EffectSource::FoeUsedAttack, NotEqual, "if.use.foe_not", AttackWord},
});

struct PlayersRow {
  EffectSource own;
  EffectCompare compare;
  std::string_view key;
};

constexpr auto PlayersRows = std::to_array<PlayersRow>({
    {EffectSource::OwnSpecialty, Equal, "if.colour.same"},
    {EffectSource::OwnLevel, Less, "if.level.lower"},
    {EffectSource::OwnHp, Less, "if.hp.lower"},
    {EffectSource::OwnHp, Greater, "if.hp.higher"},
    {EffectSource::OwnUsedAttack, Equal, "if.use.same"},
    {EffectSource::OwnUsedAttack, NotEqual, "if.use.different"},
});

bool againstNumber(const ConditionShape& condition) {
  return static_cast<EffectSource>(condition.right.source) == EffectSource::Constant;
}

EffectWord colourWord(std::string_view name, std::int32_t value) {
  return {.name = name, .kind = EffectWordKind::Colour, .value = value};
}

// More than a number of cards, as at least one more.
ConditionShape atLeast(ConditionShape condition) {
  if (condition.left == EffectSource::FoeDeckCount && condition.compare == Greater) {
    condition.compare = GreaterEqual;
    ++condition.right.value;
  }
  return condition;
}

bool asksForAnyCard(const ConditionShape& condition, EffectSource pile) {
  return condition.left == pile && condition.compare == Greater && condition.right.value == 0;
}

std::optional<EffectPhrase> conditionPhrase(const ConditionShape& condition) {
  if (!againstNumber(condition)) {
    const auto row = std::ranges::find_if(PlayersRows, [&](const PlayersRow& candidate) {
      return candidate.own == condition.left && candidate.compare == condition.compare &&
             static_cast<std::uint8_t>(candidate.own) + 1 == condition.right.source;
    });
    return row == PlayersRows.end() ? std::nullopt
                                    : std::optional{EffectPhrase{.key = row->key, .words = {}}};
  }
  const auto row = std::ranges::find_if(NumberRows, [&](const NumberRow& candidate) {
    return candidate.left == condition.left && candidate.compare == condition.compare;
  });
  if (row != NumberRows.end()) {
    EffectWord word = row->word;
    word.value = condition.right.value;
    return EffectPhrase{.key = row->key, .words = {word}};
  }
  // The colours before the fourth: each one by its name.
  if (condition.left == EffectSource::FoeSpecialty && condition.compare == Less &&
      condition.right.value == 3) {
    return EffectPhrase{
        .key = "if.colour.foe_three",
        .words = {colourWord("first", 0), colourWord("second", 1), colourWord("third", 2)}};
  }
  return std::nullopt;
}

// A colour from one to the next: one of two.
std::optional<EffectPhrase> foeColours(const ConditionShape& a, const ConditionShape& b) {
  if (a.left != EffectSource::FoeSpecialty || b.left != EffectSource::FoeSpecialty) {
    return std::nullopt;
  }
  const ConditionShape& low = a.compare == GreaterEqual ? a : b;
  const ConditionShape& high = a.compare == GreaterEqual ? b : a;
  if (low.compare != GreaterEqual || high.compare != LessEqual ||
      high.right.value != low.right.value + 1) {
    return std::nullopt;
  }
  return EffectPhrase{
      .key = "if.colour.foe_two",
      .words = {colourWord("first", low.right.value), colourWord("second", high.right.value)}};
}

std::optional<EffectPhrase> pairPhrase(const ConditionShape& a, const ConditionShape& b) {
  if (!againstNumber(a) || !againstNumber(b)) {
    return std::nullopt;
  }
  if (a.left == EffectSource::OwnLevel && b.left == EffectSource::FoeLevel && a.compare == Equal &&
      b.compare == Equal && a.right.value == b.right.value) {
    EffectWord level = LevelWord;
    level.value = a.right.value;
    return EffectPhrase{.key = "if.level.both", .words = {level}};
  }
  if (asksForAnyCard(a, EffectSource::OwnHandCount) &&
      asksForAnyCard(b, EffectSource::FoeHandCount)) {
    return EffectPhrase{.key = "if.hand.both_any", .words = {}};
  }
  return foeColours(a, b);
}

} // namespace

std::optional<EffectPhrase> phraseOf(std::span<const ConditionShape> conditions) {
  switch (conditions.size()) {
  case 1:
    return conditionPhrase(atLeast(conditions[0]));
  case 2:
    return pairPhrase(conditions[0], conditions[1]);
  default:
    return std::nullopt;
  }
}

} // namespace dwe::game::card_duel
