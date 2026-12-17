#pragma once

#include <string_view>

namespace dwe::app {

// A species' model is digimon/<species>/model (dwx: digimonSlug), digimon/<pack>/<name>/model for a
// species a pack adds (assets::ContentId::assetPath).
inline constexpr std::string_view SpeciesModelFolder = "digimon/";
inline constexpr std::string_view SpeciesModelName = "/model";

} // namespace dwe::app
