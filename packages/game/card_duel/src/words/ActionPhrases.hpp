#pragma once

#include <CardEffectWords.hpp>

#include <cstddef>
#include <optional>
#include <span>

#include "EffectShapes.hpp"

namespace dwe::game::card_duel {

// The phrase of the first actions of a script and how many it tells: some say one thing together,
// as a swap, or the same change to both players.
struct ActionPhrase {
  EffectPhrase phrase;
  std::size_t actions = 1;
};

[[nodiscard]] std::optional<ActionPhrase> phraseOf(std::span<const ActionShape> actions);

} // namespace dwe::game::card_duel
