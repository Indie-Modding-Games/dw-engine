#pragma once

#include <CardEffectWords.hpp>

#include <optional>
#include <span>

#include "EffectShapes.hpp"

namespace dwe::game::card_duel {

// The one phrase of all the conditions together.
[[nodiscard]] std::optional<EffectPhrase> phraseOf(std::span<const ConditionShape> conditions);

} // namespace dwe::game::card_duel
