#pragma once

#include <CoreError.hpp>
#include <DigimonTable.hpp>
#include <EvolutionInputs.hpp>
#include <MoveTable.hpp>
#include <TableReference.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::game::evolution {

// Resolves the references of the asset tables to indices, keeping the first problem.
class TableResolver {
public:
  TableResolver(const assets::DigimonTable& digimon, const assets::MoveTable& moves)
      : digimon_(&digimon), moves_(&moves) {}

  // A Digimon reference: nothing for none and for a raw number outside the Digimon table.
  std::optional<Species> species(const assets::TableReference& reference, std::string_view where);

  // The move of a Digimon's slot, by id. A raw number the extractor wrote is the original's move
  // with that number. An id or a number the move table lacks is an error.
  std::optional<std::string> move(const assets::TableReference& reference,
                                  std::string_view digimon);

  void fail(std::string problem);

  [[nodiscard]] const std::optional<core::Error>& error() const { return error_; }

private:
  const assets::DigimonTable* digimon_;
  const assets::MoveTable* moves_;
  std::optional<core::Error> error_;
};

// The species a row of the evolution table belongs to: the one it names, else its place in the
// original (a row whose Digimon is a raw number outside the table), counted from `first`; none for
// a row that has neither.
[[nodiscard]] std::optional<Species> ownerOf(std::optional<Species> named,
                                             std::optional<std::int32_t> place, Species first);

[[nodiscard]] Level levelFrom(std::int32_t level);

} // namespace dwe::game::evolution
