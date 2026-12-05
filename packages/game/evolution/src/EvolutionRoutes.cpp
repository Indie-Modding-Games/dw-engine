#include <CoreLog.hpp>
#include <EvolutionMessages.hpp>
#include <EvolutionRoutes.hpp>
#include <EvolutionTables.hpp>

#include <algorithm>
#include <utility>

#include "tables/TableResolver.hpp"

namespace dwe::game::evolution {

namespace {

Requirement requirementFrom(const assets::EvolutionRequirementEntry& row, TableResolver& resolver) {
  return {.from = resolver.species(row.digimon, EvolutionTableRole),
          .minimum = {.hp = row.hp,
                      .mp = row.mp,
                      .offense = row.offense,
                      .defense = row.defense,
                      .speed = row.speed,
                      .brains = row.brain},
          .careMistakes = row.care,
          .weight = row.weight,
          .discipline = row.discipline,
          .happiness = row.happiness,
          .battles = row.battles,
          .learnedMoves = row.techs,
          .careIsMaximum = (row.flags & CareIsMaximumFlag) != 0,
          .battlesAreMaximum = (row.flags & BattlesAreMaximumFlag) != 0};
}

std::optional<Species> modelStandIn(const assets::DigimonTable& digimon, Species species,
                                    std::span<const Species> sources) {
  if (sources.empty()) {
    return std::nullopt;
  }
  const auto nameOf = [&digimon](Species index) -> std::string_view {
    const auto row = std::ranges::find(digimon.digimon, index, &assets::DigimonRow::index);
    return row == digimon.digimon.end() ? std::string_view{} : std::string_view{row->name};
  };
  const std::string_view name = nameOf(species);
  const auto named = std::ranges::find_if(sources, [&](Species source) {
    const std::string_view sourceName = nameOf(source);
    return !sourceName.empty() && name.size() > sourceName.size() && name.ends_with(sourceName);
  });
  return named != sources.end() ? *named : sources.front();
}

// A row belongs to the Digimon it names, so a pack's new Digimon finds its rows whatever index it
// got; a row whose Digimon is a raw number outside the table keeps its place by index, as the
// original's.
std::map<Species, Requirement> requirementsOf(const assets::EvolutionTable& evolution,
                                              TableResolver& resolver) {
  std::map<Species, Requirement> requirements;
  for (const assets::EvolutionRequirementEntry& row : evolution.requirements) {
    if (const auto target =
            ownerOf(resolver.species(row.target, EvolutionTableRole), row.index, 0)) {
      requirements.insert_or_assign(*target, requirementFrom(row, resolver));
    }
  }
  return requirements;
}

// The species of a path's references that have a model.
std::vector<Species> modelledOf(std::span<const assets::TableReference> references,
                                TableResolver& resolver, const SpeciesCatalogue& modelled) {
  std::vector<Species> species;
  for (const assets::TableReference& reference : references) {
    if (const auto found = resolver.species(reference, EvolutionTableRole);
        found && modelled.drawable(*found)) {
      species.push_back(*found);
    }
  }
  return species;
}

// The evolution paths by owner, and the form a species without a model is drawn as.
struct PathMaps {
  std::map<Species, std::vector<Species>> paths;
  std::map<Species, Species> drawnAs;
};

// evolution.c: EVOLUTION_PATHS[currentDigimon - 1]: entry i is the chart of type i + 1.
// A target without a model is left out: evolving into it would leave nothing to draw.
PathMaps pathsOf(const assets::DigimonTable& digimon, const assets::EvolutionTable& evolution,
                 TableResolver& resolver, const SpeciesCatalogue& modelled) {
  PathMaps maps;
  for (const assets::EvolutionPathEntry& row : evolution.paths) {
    std::vector<Species> targets = modelledOf(row.to, resolver, modelled);
    const auto owner = ownerOf(resolver.species(row.digimon, EvolutionTableRole), row.index, 1);
    if (!owner) {
      continue;
    }
    maps.paths.insert_or_assign(*owner, std::move(targets));
    if (modelled.drawable(*owner)) {
      continue;
    }
    if (const auto standIn =
            modelStandIn(digimon, *owner, modelledOf(row.from, resolver, modelled))) {
      maps.drawnAs.insert_or_assign(*owner, *standIn);
    }
  }
  return maps;
}

// item.c: handleEvoItems: EVOLUTION_ITEM_TARGET, as dwx extracts it into the item effects, then the
// evolution table's own item targets.
std::map<std::string, Species, std::less<>>
itemTargetsOf(const assets::DigimonTable& digimon, const assets::EvolutionTable& evolution,
              const assets::ItemEffectTable& itemEffects, TableResolver& resolver) {
  std::map<std::string, Species, std::less<>> targets;
  for (const assets::ItemEffectEntry& row : itemEffects.effects) {
    if (row.handler != assets::ItemHandler::Evolution) {
      continue;
    }
    // A pack's own item (a row with no original number) whose form the mounted species table lacks
    // leads nowhere: the game pack's rare items name forms of the base, and a base without them
    // still loads.
    if (row.index < 0 && row.evolvesTo && digimon.find(*row.evolvesTo) == nullptr) {
      core::logWarning("{}",
                       messages::formatMessage(messages::UnknownReference, ItemEffectsTableRole,
                                               messages::DigimonWhat, *row.evolvesTo));
      continue;
    }
    if (const auto target = resolver.species(row.evolvesTo, ItemEffectsTableRole); target) {
      targets.insert_or_assign(row.item, *target);
    }
  }
  for (const assets::EvolutionItemTargetEntry& row : evolution.itemTargets) {
    const auto target = resolver.species(row.target, EvolutionTableRole);
    if (row.item && target) {
      targets.insert_or_assign(*row.item, *target);
    }
  }
  return targets;
}

} // namespace

EvolutionRoutes EvolutionRoutes::build(const assets::DigimonTable& digimon,
                                       const assets::EvolutionTable& evolution,
                                       const assets::ItemEffectTable& itemEffects,
                                       const SpeciesCatalogue& species, TableResolver& resolver) {
  EvolutionRoutes routes;
  routes.requirements_ = requirementsOf(evolution, resolver);
  PathMaps paths = pathsOf(digimon, evolution, resolver, species);
  routes.paths_ = std::move(paths.paths);
  routes.drawnAs_ = std::move(paths.drawnAs);
  routes.itemTargets_ = itemTargetsOf(digimon, evolution, itemEffects, resolver);
  return routes;
}

const Requirement* EvolutionRoutes::requirement(Species target) const {
  const auto found = requirements_.find(target);
  return found == requirements_.end() ? nullptr : &found->second;
}

std::span<const Species> EvolutionRoutes::pathTargets(Species from) const {
  const auto found = paths_.find(from);
  if (found == paths_.end()) {
    return {};
  }
  return found->second;
}

Species EvolutionRoutes::drawnAs(Species species) const {
  const auto found = drawnAs_.find(species);
  return found == drawnAs_.end() ? species : found->second;
}

std::optional<Species> EvolutionRoutes::itemTarget(std::string_view item) const {
  const auto found = itemTargets_.find(item);
  if (found == itemTargets_.end()) {
    return std::nullopt;
  }
  return found->second;
}

} // namespace dwe::game::evolution
