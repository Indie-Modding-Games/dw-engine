#pragma once

#include <OriginalIndex.hpp>
#include <dwe/assets/digimon_table.hpp>

namespace dwe::session {

// The disc's species numbers that the original's scripts still use (a number in
// load_species_model, store_partner_species, store_species_type): the story's one way between them
// and the species' ids (D10). Only the disc's species have one.
species::OriginalIndex storyOriginalIndex(const assets::DigimonTable& table);

} // namespace dwe::session
