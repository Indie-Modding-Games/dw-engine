#include <ReferenceFallback.hpp>

#include <array>
#include <cstddef>

namespace dwe::modules {
namespace {

constexpr std::array Fallbacks{
    ReferenceFallback{.reference = Reference::EvolutionEdge,
                      .name = "evolution_edge",
                      .outcome = LoadOutcome::Pruned,
                      .fallback = "the edge is pruned"},
    ReferenceFallback{.reference = Reference::Model,
                      .name = "model",
                      .outcome = LoadOutcome::Replaced,
                      .fallback = "a stand-in model draws it: its drawn_as form or a generic one "
                                  "of its level"},
    ReferenceFallback{.reference = Reference::MapSpawn,
                      .name = "map_spawn",
                      .outcome = LoadOutcome::Pruned,
                      .fallback = "that spawn is skipped"},
    ReferenceFallback{.reference = Reference::ChartCell,
                      .name = "chart_cell",
                      .outcome = LoadOutcome::Pruned,
                      .fallback = "the cell is hidden and the chart is laid out again"},
    ReferenceFallback{.reference = Reference::PartnerSpecies,
                      .name = "partner_species",
                      .outcome = LoadOutcome::Replaced,
                      .fallback = "the partner plays as the last installed form of its line until "
                                  "it is back"},
    ReferenceFallback{.reference = Reference::RulesetSpecies,
                      .name = "ruleset_species",
                      .outcome = LoadOutcome::Pruned,
                      .fallback = "the mod ruleset's row that names it is left out (in the base "
                                  "ruleset it is an error)"},
    ReferenceFallback{.reference = Reference::Species,
                      .name = "species",
                      .outcome = LoadOutcome::Disabled,
                      .fallback = "only that species is turned off"},
    ReferenceFallback{.reference = Reference::Mod,
                      .name = "mod",
                      .outcome = LoadOutcome::Disabled,
                      .fallback = "only that mod is turned off"},
    ReferenceFallback{.reference = Reference::UiAddon,
                      .name = "ui_addon",
                      .outcome = LoadOutcome::Replaced,
                      .fallback = "the default skin is used"},
    ReferenceFallback{.reference = Reference::OptionalFeature,
                      .name = "optional_feature",
                      .outcome = LoadOutcome::Disabled,
                      .fallback = "its null object runs and its menu is hidden"},
    ReferenceFallback{.reference = Reference::SaveData,
                      .name = "save_data",
                      .outcome = LoadOutcome::Kept,
                      .fallback = "the save keeps it untouched and writes it back"},
    ReferenceFallback{.reference = Reference::SpeciesSound,
                      .name = "species_sound",
                      .outcome = LoadOutcome::Replaced,
                      .fallback = "the sound of the species it is like plays, or the generic one"},
};

} // namespace

std::span<const ReferenceFallback> referenceFallbacks() {
  return Fallbacks;
}

const ReferenceFallback& fallbackOf(Reference reference) {
  return Fallbacks.at(static_cast<std::size_t>(reference));
}

std::string_view outcomeName(LoadOutcome outcome) {
  switch (outcome) {
  case LoadOutcome::Pruned:
    return "pruned";
  case LoadOutcome::Disabled:
    return "disabled";
  case LoadOutcome::Replaced:
    return "fallback";
  case LoadOutcome::Kept:
    return "kept";
  case LoadOutcome::Conflict:
    return "conflict";
  }
  return "disabled";
}

} // namespace dwe::modules
