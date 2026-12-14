#include <BattleBoostedMoves.hpp>
#include <BattlePartnerForms.hpp>
#include <BattleSpeciesRows.hpp>
#include <PartnerMoves.hpp>
#include <Ruleset.hpp>
#include <SessionMessages.hpp>
#include <SpeciesExtra.hpp>
#include <Traits.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace dwe::session {

core::Result<void> BattlePartnerForms::read(const ruleset::Ruleset& rules,
                                            const ruleset::SpeciesExtra& extra,
                                            const BattleSpeciesRows& rows,
                                            game::battle::MoveCatalog& catalog) {
  if (auto patched = readPatches(extra, catalog); !patched) {
    return patched;
  }
  auto traits = ruleset::readTraitRules(rules, extra);
  if (!traits) {
    return std::unexpected{traits.error()};
  }
  traits_ = std::move(*traits);
  return readBoosted(rules, rows, catalog);
}

core::Result<void> BattlePartnerForms::readPatches(const ruleset::SpeciesExtra& extra,
                                                   game::battle::MoveCatalog& catalog) {
  types_.clear();
  variants_.clear();
  scales_.clear();
  for (const auto& [id, patch] : extra.species) {
    if (patch.fieldScale) {
      scales_.insert_or_assign(id, *patch.fieldScale);
    }
    if (patch.partnerType) {
      types_.insert_or_assign(
          id, static_cast<game::battle::DigimonType>(std::clamp(
                  *patch.partnerType, 0, static_cast<int>(game::battle::DigimonType::Virus))));
    }
    for (const auto& [move, change] : patch.partnerMoves) {
      const auto ref = catalog.find(move);
      if (!ref) {
        return core::fail(messages::formatMessage(messages::UnknownPartnerMove, id, move));
      }
      variants_[id].insert_or_assign(move, catalog.addVariant(*ref, change.power, change.iframes));
    }
  }
  return {};
}

core::Result<void> BattlePartnerForms::readBoosted(const ruleset::Ruleset& rules,
                                                   const BattleSpeciesRows& rows,
                                                   game::battle::MoveCatalog& catalog) {
  boosted_.clear();
  const ruleset::Section* section = rules.section(game::battle::BoostedMovesSection);
  if (section == nullptr) {
    return {};
  }
  auto boosted = game::battle::readBoostedMoveRules(*section);
  if (!boosted) {
    return std::unexpected{boosted.error()};
  }
  for (const auto& [species, move] : boosted->species) {
    const assets::DigimonRow* row = rows.rowOf(species);
    const auto ref = catalog.find(move);
    if (row == nullptr || !ref || !catalog.at(*ref).learnable ||
        !std::ranges::contains(row->moves, std::optional<std::string>{move})) {
      continue;
    }
    std::size_t base = *ref;
    if (const auto own = variants_.find(species); own != variants_.end()) {
      if (const auto variant = own->second.find(move); variant != own->second.end()) {
        base = variant->second;
      }
    }
    boosted_.insert_or_assign(species, std::pair{move, catalog.addBoosted(base, *boosted)});
  }
  return {};
}

ruleset::TraitEffects BattlePartnerForms::traitsOf(std::string_view species,
                                                   std::int32_t level) const {
  return ruleset::speciesEffects(traits_, species, level);
}

void BattlePartnerForms::dress(game::battle::Combatant& fighter, std::string_view species) const {
  if (const auto type = types_.find(species); type != types_.end()) {
    fighter.type = type->second;
  }
  // A partner of a species with a size patch fights with its body (radius, height) at that size.
  if (const auto scale = scales_.find(species); scale != scales_.end()) {
    const auto scaled = [&](std::int32_t length) {
      return static_cast<std::int32_t>(std::lround(static_cast<float>(length) * scale->second));
    };
    fighter.radius = scaled(fighter.radius);
    fighter.height = scaled(fighter.height);
  }
  if (const auto variants = variants_.find(species); variants != variants_.end()) {
    fighter.moveVariants = variants->second;
  }
}

void BattlePartnerForms::boost(game::battle::Combatant& fighter, std::string_view species,
                               std::vector<std::string> known,
                               const game::battle::MoveCatalog& catalog) const {
  const auto pick = boosted_.find(species);
  if (pick == boosted_.end()) {
    return;
  }
  const auto& [move, ref] = pick->second;
  std::ranges::sort(known);
  if (knowsTechnique(PartnerMoves{.learned = std::move(known), .equipped = {}}, catalog, move)) {
    fighter.moveVariants.insert_or_assign(move, ref);
  }
}

std::optional<std::string_view> BattlePartnerForms::boostedMoveOf(std::string_view species) const {
  const auto pick = boosted_.find(species);
  if (pick == boosted_.end()) {
    return std::nullopt;
  }
  return pick->second.first;
}

} // namespace dwe::session
