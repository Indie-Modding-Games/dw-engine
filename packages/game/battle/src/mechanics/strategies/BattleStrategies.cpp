#include <BattleStrategies.hpp>

#include <string>

#include "mechanics/strategies/original_strategies.hpp"

namespace dwe::game::battle {

BattleStrategyRegistries::BattleStrategyRegistries()
    : partnerAi("partner battle AI"), enemyAi("enemy battle AI"), damage("battle damage formula"),
      obedience("battle obedience") {
  partnerAi.add(std::string{OriginalStrategy}, &makeOriginalPartnerAi);
  enemyAi.add(std::string{OriginalStrategy}, &makeOriginalEnemyAi);
  damage.add(std::string{OriginalStrategy}, &makeOriginalDamage);
  obedience.add(std::string{OriginalStrategy}, &makeOriginalObedience);
}

core::Result<void> checkStrategyNames(const BattleStrategyRegistries& registries,
                                      const ruleset::Section& section) {
  if (auto checked = registries.partnerAi.check(section, PartnerAiPath); !checked) {
    return checked;
  }
  if (auto checked = registries.enemyAi.check(section, EnemyAiPath); !checked) {
    return checked;
  }
  if (auto checked = registries.damage.check(section, DamagePath); !checked) {
    return checked;
  }
  return registries.obedience.check(section, ObediencePath);
}

core::Result<BattleStrategies> createStrategies(const BattleStrategyRegistries& registries,
                                                const ruleset::Section& section) {
  auto partnerAi = registries.partnerAi.create(section, PartnerAiPath);
  if (!partnerAi) {
    return std::unexpected{partnerAi.error()};
  }
  auto enemyAi = registries.enemyAi.create(section, EnemyAiPath);
  if (!enemyAi) {
    return std::unexpected{enemyAi.error()};
  }
  auto damage = registries.damage.create(section, DamagePath);
  if (!damage) {
    return std::unexpected{damage.error()};
  }
  auto obedience = registries.obedience.create(section, ObediencePath);
  if (!obedience) {
    return std::unexpected{obedience.error()};
  }
  return BattleStrategies{.partnerAi = std::move(*partnerAi),
                          .enemyAi = std::move(*enemyAi),
                          .damage = std::move(*damage),
                          .obedience = std::move(*obedience)};
}

core::Result<void> checkStrategyNames(const ruleset::Section& section) {
  return checkStrategyNames(BattleStrategyRegistries{}, section);
}

core::Result<BattleStrategies> createStrategies(const ruleset::Section& section) {
  return createStrategies(BattleStrategyRegistries{}, section);
}

BattleStrategies originalStrategies() {
  return {.partnerAi = makeOriginalPartnerAi(),
          .enemyAi = makeOriginalEnemyAi(),
          .damage = makeOriginalDamage(),
          .obedience = makeOriginalObedience()};
}

} // namespace dwe::game::battle
