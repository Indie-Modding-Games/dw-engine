#pragma once

#include <CoreError.hpp>
#include <DigimonTable.hpp>

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::ruleset {
class Ruleset;
} // namespace dwe::ruleset

namespace dwe::session {

// The species rows the battles read: the ruleset's table with its species patches, and for a
// species whose row lists no move (an enemy's copy the developer's evolve made the partner) a copy
// with its stand-in's moves.
class BattleSpeciesRows {
public:
  explicit BattleSpeciesRows(std::optional<assets::DigimonTable> table)
      : table_(std::move(table)) {}

  // Reads the table when none was given, then lends the stand-ins' moves.
  core::Result<void> load(const assets::VirtualFileSystem* files, const ruleset::Ruleset& rules);
  // The table, once read; null before.
  [[nodiscard]] const assets::DigimonTable* table() const { return table_ ? &*table_ : nullptr; }
  // The row a partner of a species fights with.
  [[nodiscard]] const assets::DigimonRow* rowOf(std::string_view species) const;

private:
  void borrowMoves();

  std::optional<assets::DigimonTable> table_;
  std::map<std::string, assets::DigimonRow, std::less<>> borrowed_;
};

} // namespace dwe::session
