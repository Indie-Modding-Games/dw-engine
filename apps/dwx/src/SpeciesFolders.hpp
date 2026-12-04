#pragma once

#include <dwe/core/error.hpp>

#include "base_pack.hpp"

namespace dwe::dwx {

// Moves the disc's per-species tables (data/digimon, data/raise, data/evolution,
// data/evolution_chart, data/skeletons) and the species' names of the main text into one folder
// per species, `digimon/<id>/` (D10, apps/docs/modding/species.md). A run without data/digimon is
// left as it is.
core::Result<void> splitSpeciesTables(ExtractionRun& run);

} // namespace dwe::dwx
