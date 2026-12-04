#pragma once

#include <SpeciesId.hpp>
#include <dwe/assets/OriginalSpeciesTables.hpp>

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace dwe::species {

// The format of a species folder that this engine reads (species.yaml `format`).
inline constexpr std::int32_t SpeciesFormat = assets::SpeciesFolderFormat;

// The six battle stats, as the evolution's reference stats and requirements name them.
struct SpeciesStats {
  std::int32_t hp = 0;
  std::int32_t mp = 0;
  std::int32_t offense = 0;
  std::int32_t defense = 0;
  std::int32_t speed = 0;
  std::int32_t brains = 0;

  friend bool operator==(const SpeciesStats&, const SpeciesStats&) = default;
};

// How the partner of this species is cared for (the care table's row).
struct SpeciesCare {
  std::array<std::int32_t, 8> hungerHours{7, 12, 18, -1, -1, -1, -1, -1};
  std::int32_t energyCap = 50;
  std::int32_t energyThreshold = 10;
  std::int32_t energyUsage = 2;
  std::int32_t poopTimer = 20;
  std::int32_t poopSize = 6;
  std::string favoriteFood = "meat";
  std::int32_t sleepCycle = 2;
  std::int32_t favoredRegion = 1;
  std::int32_t trainingType = 1;
  std::int32_t weight = 12;
  // The portrait camera.
  std::array<std::int32_t, 3> view{600, 200, -2000};
};

// species.yaml: who the species is and how it fights and is raised.
struct SpeciesDefinition {
  SpeciesId id;
  // 1 baby, 2 in-training, 3 rookie, 4 champion, 5 ultimate (assets::DigimonRow::level).
  std::int32_t level = 0;
  std::int32_t type = 0;
  std::int32_t radius = 90;
  std::int32_t height = 180;
  // What it gets on evolving into it (the evolution's reference stats).
  SpeciesStats stats{};
  SpeciesCare care{};
  std::vector<std::string> moves{};
  // The species it needs installed, by species id.
  std::vector<SpeciesId> dependencies{};
};

// What a partner needs to take an edge; every field is optional.
struct EdgeRequirements {
  std::optional<SpeciesStats> stats{};
  std::optional<std::int32_t> careMistakesMax{};
  std::optional<std::int32_t> weight{};
  std::optional<std::int32_t> discipline{};
  std::optional<std::int32_t> happiness{};
  std::optional<std::int32_t> battlesMin{};
  std::optional<std::int32_t> battlesMax{};
  std::optional<std::int32_t> techniques{};

  friend bool operator==(const EdgeRequirements&, const EdgeRequirements&) = default;
};

// An evolution from one species to another, declared by either of them (evolution.yaml). The ends
// are content ids, as the tables name them: a base species (`species_a`) or an installed one
// (`author:name`).
struct SpeciesEdge {
  std::string from{};
  std::string to{};
  EdgeRequirements requirements{};
  // Higher first among the targets the edge adds to its source.
  std::int32_t priority = 0;
  // The species whose evolution.yaml declares it.
  SpeciesId declaredBy;
};

// chart.yaml: where a new species would like its cell on the evolution chart.
struct ChartHint {
  // A species (content id) to sit next to; the level's first column when there is none.
  std::optional<std::string> near{};
};

// text/<lang>.yaml: the species' name and description in one language.
struct SpeciesText {
  std::string name{};
  std::string description{};
};

// Its texts by language code (`en`, `es`, ...); English must be there.
using SpeciesTexts = std::map<std::string, SpeciesText, std::less<>>;

} // namespace dwe::species
