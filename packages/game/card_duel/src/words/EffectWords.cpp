#include <CardEffectWords.hpp>

#include <algorithm>
#include <array>
#include <utility>

#include "ActionPhrases.hpp"
#include "ConditionPhrases.hpp"
#include "EffectShapes.hpp"

namespace dwe::game::card_duel {

namespace {

// The cards an action takes, and where from.
struct Taking {
  ActionKind kind;
  EffectSource pile;
};

constexpr auto Takings = std::to_array<Taking>({
    {ActionKind::DiscardOwnHand, EffectSource::OwnHandCount},
    {ActionKind::DiscardFoeHand, EffectSource::FoeHandCount},
    {ActionKind::MillOwnDeck, EffectSource::OwnDeckCount},
    {ActionKind::MillFoeDeck, EffectSource::FoeDeckCount},
    {ActionKind::DiscardOwnPoints, EffectSource::OwnPointCards},
    {ActionKind::DiscardFoePoints, EffectSource::FoePointCards},
    {ActionKind::DrawOwn, EffectSource::OwnDeckCount},
    {ActionKind::DrawPartner, EffectSource::OwnDeckCount},
    {ActionKind::DrawPartner, EffectSource::OwnHandCount},
    {ActionKind::RecoverOwnDiscard, EffectSource::OwnDiscardEmpty},
});

// What the card's player can pay with.
bool pays(ActionKind kind) {
  return kind == ActionKind::DiscardOwnHand || kind == ActionKind::MillOwnDeck ||
         kind == ActionKind::DiscardOwnPoints;
}

bool takesFrom(ActionKind kind, EffectSource pile) {
  return std::ranges::any_of(
      Takings, [&](const Taking& taking) { return taking.kind == kind && taking.pile == pile; });
}

// Whether a condition only asks that there are cards for that action to take.
bool isRoomFor(const ConditionShape& condition, const ActionShape& action) {
  if (!takesFrom(action.kind, condition.left) ||
      static_cast<EffectSource>(condition.right.source) != EffectSource::Constant) {
    return false;
  }
  const std::int32_t least = condition.right.value;
  switch (condition.compare) {
  case EffectCompare::Greater:
    return least == 0;
  case EffectCompare::GreaterEqual:
    return least <= action.value.number;
  case EffectCompare::Less: // a free place in the hand
    return action.kind == ActionKind::DrawPartner;
  case EffectCompare::Equal: // the discard pile is not empty
    return condition.left == EffectSource::OwnDiscardEmpty && least == 0;
  default:
    return false;
  }
}

struct Script {
  std::vector<ConditionShape> conditions;
  std::vector<ActionShape> actions;
};

template <class Shape, class Part>
bool readShapes(const std::vector<Part>& parts, std::vector<Shape>& shapes) {
  for (const Part& part : parts) {
    const auto shape = shapeOf(part);
    if (!shape) {
      return false;
    }
    shapes.push_back(*shape);
  }
  return true;
}

bool reads(const ActionShape& action, EffectSource source) {
  return action.value.source == source;
}

bool isRivalPile(EffectSource source) {
  return source == EffectSource::FoeHandCount || source == EffectSource::FoeDeckCount ||
         source == EffectSource::FoePointCards;
}

// Whether a condition on the rival's cards decides more than taking them.
bool decidesTheRest(const ConditionShape& condition, std::span<const ActionShape> actions) {
  return isRivalPile(condition.left) &&
         std::ranges::any_of(actions, [&](const ActionShape& action) {
           return !takesFrom(action.kind, condition.left);
         });
}

// Whether the condition and another one ask both players for a hand.
bool asksBothHands(const ConditionShape& condition, std::span<const ConditionShape> all) {
  return condition.left == EffectSource::OwnHandCount &&
         std::ranges::contains(all, EffectSource::FoeHandCount, &ConditionShape::left);
}

// Takes out the conditions that only ask for the cards an action takes. The action of the first
// one, when the player pays with it, goes to the front: it is what the rest of the effect costs,
// unless the rest counts those cards. Whether one did.
bool takeCost(Script& script) {
  bool costs = false;
  const std::vector<ConditionShape> all = script.conditions;
  std::erase_if(script.conditions, [&](const ConditionShape& condition) {
    if (decidesTheRest(condition, script.actions) || asksBothHands(condition, all)) {
      return false;
    }
    const auto action = std::ranges::find_if(script.actions, [&](const ActionShape& candidate) {
      return isRoomFor(condition, candidate);
    });
    if (action == script.actions.end()) {
      return false;
    }
    const bool counted = std::ranges::any_of(script.actions, [&](const ActionShape& candidate) {
      return reads(candidate, condition.left);
    });
    if (!costs && !counted && pays(action->kind)) {
      std::rotate(script.actions.begin(), action, std::next(action));
      costs = true;
    }
    return true;
  });
  return costs;
}

std::optional<std::vector<EffectPhrase>> phrasesOf(std::span<const ActionShape> actions) {
  std::vector<EffectPhrase> phrases;
  while (!actions.empty()) {
    auto next = phraseOf(actions);
    if (!next) {
      return std::nullopt;
    }
    phrases.push_back(std::move(next->phrase));
    actions = actions.subspan(next->actions);
  }
  return phrases;
}

} // namespace

std::optional<EffectSaying> sayEffect(const EffectScript& effect) {
  Script script;
  if (effect.priority == 0 || effect.actions.empty() ||
      !readShapes(effect.conditions, script.conditions) ||
      !readShapes(effect.actions, script.actions)) {
    return std::nullopt;
  }
  const bool costs = takeCost(script);
  auto effects = phrasesOf(script.actions);
  if (!effects) {
    return std::nullopt;
  }
  EffectSaying saying{.when = std::nullopt, .effects = std::move(*effects)};
  if (!script.conditions.empty()) {
    saying.when = phraseOf(script.conditions);
    return saying.when ? std::optional{std::move(saying)} : std::nullopt;
  }
  if (costs && saying.effects.size() > 1) {
    saying.when = std::move(saying.effects.front());
    saying.effects.erase(saying.effects.begin());
    saying.costs = true;
  }
  return saying;
}

} // namespace dwe::game::card_duel
