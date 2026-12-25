#pragma once

#include <CardDuelCards.hpp>

#include <cstddef>
#include <optional>

namespace dwe::game::card_duel {

// The type a support asks its player's creature to be, if it asks for one.
[[nodiscard]] std::optional<std::uint8_t> typeAsked(const EffectScript& support);

// Whether a support raises an attack (0 to 2) of its player's creature.
[[nodiscard]] bool raisesAttack(const EffectScript& support, std::size_t attack);

} // namespace dwe::game::card_duel
