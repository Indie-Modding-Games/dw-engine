#pragma once

#include <CardDuelCards.hpp>
#include <CardDuelEffects.hpp>

#include <cstdint>
#include <optional>

// The sums of the effect language without their idle parts: `(own circle + 300) + 0` is "300 more".
namespace dwe::game::card_duel {

enum class ValueForm : std::uint8_t {
  Constant,        // number
  Plus,            // itself + number
  Minus,           // itself - number
  Times,           // itself * number
  Divided,         // itself / number
  Source,          // another value
  PlusSource,      // itself + another value
  TimesSource,     // itself * another value
  PlusSourceTimes, // itself + another value * number
};

struct ValueShape {
  ValueForm form = ValueForm::Constant;
  std::int32_t number = 0;
  EffectSource source = EffectSource::Constant;

  friend bool operator==(const ValueShape&, const ValueShape&) = default;
};

struct ActionShape {
  ActionKind kind = ActionKind::SetOwnSpecialty;
  ValueShape value;

  friend bool operator==(const ActionShape&, const ActionShape&) = default;
};

// One value against a constant or another one; a comparison between the two players has the card's
// own on the left.
struct ConditionShape {
  EffectSource left = EffectSource::Constant;
  EffectCompare compare = EffectCompare::Equal;
  EffectOperand right;
};

// Nothing for a sum of any other shape.
[[nodiscard]] std::optional<ActionShape> shapeOf(const EffectAction& action);
[[nodiscard]] std::optional<ConditionShape> shapeOf(const EffectCondition& condition);

} // namespace dwe::game::card_duel
