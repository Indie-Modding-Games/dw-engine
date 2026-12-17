#include <BattleWildEvolution.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include "core/BattleNumbers.hpp"

namespace dwe::game::battle {

namespace {

constexpr std::int32_t PoolCap = 9999;
constexpr std::size_t FormTechniques = 3;

bool technique(const BattleMove& move) {
  return move.power > 0 && !move.finisher && !move.counter && !supports(move);
}

std::int32_t formScaled(std::int32_t value, std::int32_t percent, std::int32_t cap) {
  const auto grown = static_cast<std::int32_t>(
      std::min<std::int64_t>(static_cast<std::int64_t>(value) * percent / WideHundred, cap));
  return std::max(value, grown);
}

void listedMoves(Combatant& form, const WildEvolutionTarget& target, const MoveCatalog& catalog) {
  std::size_t slot = 0;
  for (const std::string& id : target.moves) {
    const std::optional<MoveRef> ref = catalog.find(id);
    if (!ref) {
      continue;
    }
    if (catalog.at(*ref).finisher) {
      form.moves.at(FinisherSlot) = id;
    } else if (slot < FinisherSlot) {
      form.moves.at(slot++) = id;
    }
  }
}

void speciesMoves(Combatant& form, const assets::DigimonRow& species, const MoveCatalog& catalog) {
  std::size_t slot = 0;
  for (const std::optional<std::string>& id : species.moves) {
    const std::optional<MoveRef> ref = id ? catalog.find(*id) : std::nullopt;
    if (!ref) {
      continue;
    }
    if (catalog.at(*ref).finisher) {
      form.moves.at(FinisherSlot) = *id;
    } else if (slot < FormTechniques && technique(catalog.at(*ref))) {
      form.moves.at(slot++) = *id;
    }
  }
}

} // namespace

std::optional<Combatant> wildFormOf(const Combatant& enemy, const assets::DigimonRow& species,
                                    const WildEvolutionTarget& target, const MoveCatalog& catalog,
                                    std::int32_t statPercent, std::int32_t statCap) {
  if (species.level <= enemy.level) {
    return std::nullopt;
  }
  Combatant form = combatantOf(species);
  form.moves = {};
  if (target.moves.empty()) {
    speciesMoves(form, species, catalog);
  } else {
    listedMoves(form, target, catalog);
  }
  const bool fights = std::ranges::any_of(form.moves, [&catalog](const auto& id) {
    const std::optional<MoveRef> ref = id ? catalog.find(*id) : std::nullopt;
    return ref && technique(catalog.at(*ref));
  });
  if (!fights) {
    return std::nullopt;
  }
  std::int32_t liked = 1;
  for (std::size_t slot = 0; slot < FinisherSlot; ++slot) {
    liked = std::max(liked, enemy.movePriorities.at(slot));
  }
  for (std::size_t slot = 0; slot < FinisherSlot; ++slot) {
    form.movePriorities.at(slot) = form.moves.at(slot) ? liked : 0;
  }
  form.movePriorities.at(FinisherSlot) = enemy.movePriorities.at(FinisherSlot);
  const CombatStats& from = enemy.stats;
  form.stats = {.maxHp = formScaled(from.maxHp, statPercent, PoolCap),
                .maxMp = formScaled(from.maxMp, statPercent, PoolCap),
                .offense = formScaled(from.offense, statPercent, statCap),
                .defense = formScaled(from.defense, statPercent, statCap),
                .speed = formScaled(from.speed, statPercent, statCap),
                .brain = formScaled(from.brain, statPercent, statCap)};
  form.hp = form.stats.maxHp;
  form.mp = form.stats.maxMp;
  form.chargeMode = enemy.chargeMode;
  form.focusesPartner = enemy.focusesPartner;
  form.bits = enemy.bits;
  form.dropItem = enemy.dropItem;
  form.dropChance = enemy.dropChance;
  form.position = enemy.position;
  return form;
}

std::int32_t wildStatPercent(const WildEvolutionRules& rules, std::int32_t level) {
  const auto found = rules.statPercent.find(level);
  return found != rules.statPercent.end() ? found->second : static_cast<std::int32_t>(WideHundred);
}

} // namespace dwe::game::battle
