#include <SpeciesEdges.hpp>

#include <algorithm>
#include <ranges>

namespace dwe::species {

namespace {

constexpr std::int32_t EdgeNoRequirement = -1;
constexpr std::int32_t BattlesAreMaximum = 0x01;
constexpr std::int32_t CareIsMaximum = 0x10;

assets::EvolutionPathEntry& pathRow(assets::EvolutionTable& table, const std::string& species) {
  const auto found =
      std::ranges::find(table.paths, std::optional{species}, &assets::EvolutionPathEntry::digimon);
  if (found != table.paths.end()) {
    return *found;
  }
  table.paths.push_back({.digimon = species, .index = std::nullopt});
  return table.paths.back();
}

// Into the first free slot after the last one taken, or a new slot past the end.
void addAfterLast(std::vector<assets::TableReference>& slots, const std::string& species) {
  if (std::ranges::contains(slots, std::optional{species})) {
    return;
  }
  const auto last = std::ranges::find_if(slots | std::views::reverse,
                                         [](const auto& slot) { return slot.has_value(); });
  const auto next = static_cast<std::size_t>(std::ranges::distance(last, slots.rend()));
  if (next == slots.size()) {
    slots.emplace_back(species);
  } else {
    slots.at(next) = species;
  }
}

template <typename Row>
void replaceOrAdd(std::vector<Row>& rows, Row row) {
  const auto found = std::ranges::find(rows, row.target, &Row::target);
  if (found != rows.end()) {
    row.index = found->index;
    *found = std::move(row);
  } else {
    rows.push_back(std::move(row));
  }
}

assets::EvolutionRequirementEntry requirementOf(const SpeciesEdge& edge) {
  const EdgeRequirements& needs = edge.requirements;
  const SpeciesStats stats = needs.stats.value_or(SpeciesStats{.hp = EdgeNoRequirement,
                                                               .mp = EdgeNoRequirement,
                                                               .offense = EdgeNoRequirement,
                                                               .defense = EdgeNoRequirement,
                                                               .speed = EdgeNoRequirement,
                                                               .brains = EdgeNoRequirement});
  return {.target = edge.to,
          .index = std::nullopt,
          .digimon = edge.from,
          .hp = stats.hp,
          .mp = stats.mp,
          .offense = stats.offense,
          .defense = stats.defense,
          .speed = stats.speed,
          .brain = stats.brains,
          .care = needs.careMistakesMax.value_or(0),
          .weight = needs.weight.value_or(EdgeNoRequirement),
          .discipline = needs.discipline.value_or(EdgeNoRequirement),
          .happiness = needs.happiness.value_or(EdgeNoRequirement),
          .battles = needs.battlesMax.value_or(needs.battlesMin.value_or(EdgeNoRequirement)),
          .techs = needs.techniques.value_or(EdgeNoRequirement),
          .flags = (needs.careMistakesMax ? CareIsMaximum : 0) |
                   (needs.battlesMax ? BattlesAreMaximum : 0)};
}

} // namespace

std::vector<CatalogNote> applyEdges(const SpeciesCatalog& catalog,
                                    const assets::DigimonTable& installed,
                                    assets::EvolutionTable& table) {
  for (const CatalogSpecies& species : catalog.species()) {
    if (species.original || species.hatch) {
      continue;
    }
    const std::string id = species.definition.id.contentId();
    const SpeciesStats& stats = species.definition.stats;
    replaceOrAdd(table.statsGains, assets::EvolutionStatsGainEntry{.target = id,
                                                                   .index = std::nullopt,
                                                                   .hp = stats.hp,
                                                                   .mp = stats.mp,
                                                                   .offense = stats.offense,
                                                                   .defense = stats.defense,
                                                                   .speed = stats.speed,
                                                                   .brains = stats.brains,
                                                                   .targetDigimon = id});
  }
  EdgeSelection selection =
      catalog.activeEdges([&](std::string_view id) { return installed.find(id) != nullptr; });
  std::ranges::stable_sort(selection.edges, std::ranges::greater{}, &SpeciesEdge::priority);
  for (const SpeciesEdge& edge : selection.edges) {
    addAfterLast(pathRow(table, edge.from).to, edge.to);
    addAfterLast(pathRow(table, edge.to).from, edge.from);
    if (const auto to = catalog.find(edge.to); to && !catalog.at(*to).original) {
      replaceOrAdd(table.requirements, requirementOf(edge));
    }
  }
  return std::move(selection.pruned);
}

} // namespace dwe::species
