#include <CardEffectWords.hpp>

#include <utility>

#include "rules/Evolve.hpp"

namespace dwe::game::card_duel {

namespace {

EffectWord level(std::string_view name, Level value) {
  return {.name = name, .kind = EffectWordKind::Level, .value = static_cast<std::int32_t>(value)};
}

EffectSaying says(std::string_view key, std::vector<EffectWord> words = {}) {
  return {.when = std::nullopt, .effects = {{.key = key, .words = std::move(words)}}};
}

} // namespace

std::optional<EffectSaying> sayEffect(EvolveEffect effect) {
  switch (effect) {
  case EvolveEffect::PlusPoints:
    return says("evolve.plus_points",
                {{.name = "value", .kind = EffectWordKind::Number, .value = PlusPointsBonus}});
  case EvolveEffect::SkipLevel:
    return says("evolve.skip_level", {level("from", Level::First), level("to", Level::Third)});
  case EvolveEffect::Free:
    return says("evolve.free");
  case EvolveEffect::SameLevel:
    return says("evolve.same_level");
  case EvolveEffect::Devolve:
    return says("evolve.devolve");
  case EvolveEffect::Always:
    return says("evolve.always");
  case EvolveEffect::ArmorUp:
    return says("evolve.armor_up", {level("from", Level::Armor), level("low", Level::Second),
                                    level("high", Level::Third)});
  case EvolveEffect::ArmorDown:
    return says("evolve.armor_down", {level("from", Level::Armor)});
  }
  return std::nullopt;
}

} // namespace dwe::game::card_duel
