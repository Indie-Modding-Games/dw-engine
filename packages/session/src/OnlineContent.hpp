#pragma once

#include <ContentPrints.hpp>
#include <CoreError.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dwe::assets {
struct DigimonTable;
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::ruleset {
class Ruleset;
} // namespace dwe::ruleset

namespace dwe::session {

// What two machines compare before they play together (SHA-1, in hex).
struct OnlineContent {
  // The rules both must share: the ruleset's id, version and chain, every section's YAML and every
  // table as the packs and the ruleset's patches leave it, without the installed species' rows.
  std::string hash;
  // Each installed species: its rows, its finisher with its effect, and its model. Two players may
  // have different ones; only those they play with must be alike.
  net::ContentPrints species;
};

// The species the installed packs add, in order.
[[nodiscard]] std::vector<std::string> installedSpecies(const assets::VirtualFileSystem& files);

core::Result<OnlineContent> onlineContentOf(const ruleset::Ruleset& rules,
                                            const assets::VirtualFileSystem& files);

// The species drawn for one of `level` that this game does not have: the first of that stage by
// number, else of the nearest one below, which no player installed, so it is the same for all.
std::optional<std::string> standInSpecies(const assets::DigimonTable& table,
                                          const net::ContentPrints& installed, std::int32_t level);

} // namespace dwe::session
