#pragma once

#include <TableComposition.hpp>

#include <array>

namespace dwe::assets {

// How the packs' files of data/tournaments compose: cups by id (TableComposition.hpp); the
// schedule and the medal ids are replaced whole.
inline constexpr std::array<EntrySection, 1> TournamentEntrySections{
    {{.section = "tournaments", .entryKey = "id"}}};
inline constexpr TableComposition TournamentComposition{.sections = TournamentEntrySections};

} // namespace dwe::assets
