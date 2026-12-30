#pragma once

#include <AssetsOriginalSpeciesTables.hpp>
#include <SpeciesEffects.hpp>
#include <SpeciesId.hpp>
#include <SpeciesSounds.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace dwe::species {

// The format of a species folder that this engine reads (species.yaml `format`).
inline constexpr std::int32_t SpeciesFormat = assets::SpeciesFolderFormat;
// The level of an egg: a species of no disc whose one `to:` edge is the baby it hatches into.
inline constexpr std::int32_t EggLevel = 0;
// The level of the baby an egg hatches into.
inline constexpr std::int32_t BabyLevel = 1;
// The base game's eggs an egg without its own model can look like (`shell`).
inline constexpr std::int32_t EggShells = 4;
// The eggs the egg box holds: the base game's four and four installed ones.
inline constexpr std::size_t MaxEggs = 8;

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
  // A care-free partner (`care: { free: true }`).
  bool free = false;
};

// species.yaml `finisher:`: the species' own finisher, a move its pack adds. Its defaults are the
// base finishers' most common numbers.
struct SpeciesFinisher {
  std::int32_t power = 0;
  // The move whose effect it plays; its own `effect/<id>/` when none.
  std::optional<std::string> effect{};
  // Its specialty; the species' first when none.
  std::optional<std::int32_t> special{};
  bool area = false;
  bool dodgeable = false;
  std::int32_t accuracy = 100;
  std::int32_t status = 0;
  std::int32_t statusChance = 0;
  std::int32_t distance = 360000;
  std::int32_t iframes = 1;
  std::int32_t mpCost = 40;

  friend bool operator==(const SpeciesFinisher&, const SpeciesFinisher&) = default;
};

// species.yaml: who the species is and how it fights and is raised.
struct SpeciesDefinition {
  SpeciesId id;
  // 0 egg, 1 baby, 2 in-training, 3 rookie, 4 champion, 5 ultimate, 6 mega (community species
  // only; assets::DigimonRow::level).
  std::int32_t level = 0;
  // A disc species (its `original` block), whose level 0 is a character and not an egg.
  bool disc = false;
  std::int32_t type = 0;
  std::int32_t radius = 90;
  std::int32_t height = 180;
  // What it gets on evolving into it (the evolution's reference stats); an egg's baby starts with
  // them.
  SpeciesStats stats{};
  SpeciesCare care{};
  std::vector<std::string> moves{};
  // Its specialties (one to three), the first the one its techniques come from.
  std::vector<std::int32_t> specialties{0};
  std::optional<SpeciesFinisher> finisher{};
  // Where the techniques' effects start on it (the `battle` block's `effects`).
  assets::SpeciesEffects effects{};
  // The species it needs installed, by species id.
  std::vector<SpeciesId> dependencies{};
  // The base game's egg an egg without a model looks like.
  std::optional<std::int32_t> shell{};
  // False keeps its model out of the chibi style (an already stylised one).
  bool chibi = true;
  SpeciesSounds sounds{};

  [[nodiscard]] bool egg() const { return level == EggLevel && !disc; }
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
  // Its finisher's name, when species.yaml gives it one.
  std::string finisher{};
};

// Its texts by language code (`en`, `es`, ...); English must be there.
using SpeciesTexts = std::map<std::string, SpeciesText, std::less<>>;

} // namespace dwe::species
