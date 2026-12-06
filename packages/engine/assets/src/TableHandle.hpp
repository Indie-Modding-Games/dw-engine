#pragma once

#include <cstdint>
#include <memory>
#include <utility>

// The handle of an entry of a composed table: what the running game holds instead of the entry's id
// (apps/docs/modules/engine/assets.md#ids-in-the-session). It is the entry's place in one
// composition of the packs' tables, so it only means something to that table: only the table makes
// one, and it refuses one of another composition. A handle never leaves the session: saves,
// rulesets, data files, scripts, text keys and logs name the entry by its id.
namespace dwe::assets {

// A composition of the packs' tables. Each table read from the packs gets a new one; copies of the
// table share it. The session composes its tables once, when it starts: mounting other packs starts
// a new session from the ids. The tables and their handles own the generation's token together, so
// no later generation can take its place while one of them is alive.
class CompositionGeneration {
public:
  // A generation no table has had before.
  static CompositionGeneration fresh();

  friend bool operator==(const CompositionGeneration&, const CompositionGeneration&) = default;

private:
  struct Token {};

  explicit CompositionGeneration(std::shared_ptr<const Token> token) : token_{std::move(token)} {}

  std::shared_ptr<const Token> token_;
};

// The handle of an entry of `Table`: distinct for each table, so an item's handle is no move's.
template <typename Table>
class TableHandle {
public:
  friend bool operator==(const TableHandle&, const TableHandle&) = default;

private:
  friend Table;

  TableHandle(CompositionGeneration generation, std::uint32_t position)
      : generation_{std::move(generation)}, position_{position} {}

  CompositionGeneration generation_;
  std::uint32_t position_ = 0;
};

} // namespace dwe::assets
