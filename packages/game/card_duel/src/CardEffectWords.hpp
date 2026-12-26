#pragma once

#include <CardDuelCards.hpp>

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

// What a card's effect says, as phrases to be written in any language
// (apps/docs/modules/game/card_duel.md, "What a card says").
namespace dwe::game::card_duel {

// What a word of a phrase shows: a plain number, or a colour, an attack or a level by its number.
enum class EffectWordKind : std::uint8_t { Number, Colour, Attack, Level };

// The value of the placeholder `name` of a phrase.
struct EffectWord {
  std::string_view name;
  EffectWordKind kind = EffectWordKind::Number;
  std::int32_t value = 0;

  friend bool operator==(const EffectWord&, const EffectWord&) = default;
};

// A phrase by its key in the engine's texts (localization/<language>/card_effect).
struct EffectPhrase {
  std::string_view key;
  std::vector<EffectWord> words;

  friend bool operator==(const EffectPhrase&, const EffectPhrase&) = default;
};

// An effect: what it asks for, or what the card's player pays for it, and then what it does.
struct EffectSaying {
  std::optional<EffectPhrase> when;
  std::vector<EffectPhrase> effects;
  // `when` is the price.
  bool costs = false;
};

// Nothing when a part of the script has no phrase, when it does nothing and when its condition can
// never hold.
[[nodiscard]] std::optional<EffectSaying> sayEffect(const EffectScript& script);

[[nodiscard]] std::optional<EffectSaying> sayEffect(EvolveEffect effect);

} // namespace dwe::game::card_duel
