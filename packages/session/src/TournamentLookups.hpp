#pragma once

#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <DigimonTable.hpp>

#include <cstdint>
#include <string_view>
#include <utility>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::session {

class BattleAdapter;
class GameSession;
class StoryAdapter;

// tournament.c: getCupDataJumpTable reads the active map's script: its number and its listing.
core::Result<std::pair<std::uint16_t, core::YamlNode>>
tournamentMapListing(const assets::VirtualFileSystem& files, StoryAdapter* story);
// The row of the species with the original's number; null when unknown or without the table.
[[nodiscard]] const assets::DigimonRow* tournamentRowOfNumber(const BattleAdapter* battle,
                                                              std::int32_t number);
// The row of the species with this id; null when unknown or without the table.
[[nodiscard]] const assets::DigimonRow* tournamentRowOfId(const BattleAdapter* battle,
                                                          std::string_view id);
// The partner's species row; null when its species is unknown.
[[nodiscard]] const assets::DigimonRow* tournamentPartnerRow(const BattleAdapter& battle,
                                                             const GameSession& session);
// The same, failing when the partner's species is unknown.
core::Result<const assets::DigimonRow*> knownTournamentPartnerRow(const BattleAdapter& battle,
                                                                  const GameSession& session);
// Whether the battles' species table is read.
[[nodiscard]] bool tournamentSpeciesReady(const BattleAdapter* battle);

} // namespace dwe::session
