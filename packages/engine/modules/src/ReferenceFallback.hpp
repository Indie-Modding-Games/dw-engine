#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace dwe::modules {

// What became of something that could not load as it is (D11).
enum class LoadOutcome : std::uint8_t {
  // Left out because what it names is missing.
  Pruned,
  // Turned off on its own, the rest still loads.
  Disabled,
  // Played by a stand-in until what it names is back.
  Replaced,
  // Kept untouched because nothing reads it now.
  Kept,
  // Two contents declare the same thing differently: the one that loads later wins.
  Conflict,
};

// Every kind of reference between contents by id. Each one has its written plan B (fallbackOf), so
// a missing optional content never stops the game.
enum class Reference : std::uint8_t {
  EvolutionEdge,
  Model,
  MapSpawn,
  ChartCell,
  PartnerSpecies,
  RulesetSpecies,
  Species,
  Mod,
  UiAddon,
  OptionalFeature,
  SaveData,
  SpeciesSound,
};

// The plan B of one kind of reference, as the load report and the docs name it
// (apps/docs/architecture/optional-content.md).
struct ReferenceFallback {
  Reference reference = Reference::Mod;
  // The reference's name in the load report.
  std::string_view name;
  LoadOutcome outcome = LoadOutcome::Disabled;
  // What the game does instead, in words.
  std::string_view fallback;
};

// The written plan B of every kind of reference, in the order of Reference.
[[nodiscard]] std::span<const ReferenceFallback> referenceFallbacks();

[[nodiscard]] const ReferenceFallback& fallbackOf(Reference reference);

// The outcome's name in the load report: pruned, disabled, fallback, kept or conflict.
[[nodiscard]] std::string_view outcomeName(LoadOutcome outcome);

} // namespace dwe::modules
