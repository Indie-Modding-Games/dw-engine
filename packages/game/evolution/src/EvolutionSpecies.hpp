#pragma once

#include <DigimonTable.hpp>
#include <EvolutionInputs.hpp>
#include <RaiseTable.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace dwe::game::evolution {

class TableResolver;

// What evolution needs of a Digimon type.
struct SpeciesData {
  std::string id;
  Level level = Level::None;
  // Its first element type, which picks the move it learns on evolving; nothing for none.
  std::optional<std::int32_t> firstSpecialty;
  // The id of the move of each of its 16 slots, an entry of the move table, or nothing for an empty
  // slot.
  std::array<std::optional<std::string>, std::tuple_size_v<decltype(assets::DigimonRow::moves)>>
      moves{};
  // RAISE_DATA's default weight; 0 when the raise table has no entry.
  std::int32_t defaultWeight = 0;
};

// The species of the Digimon table by index and by id, and the ones with a model to draw.
class SpeciesCatalogue {
public:
  static SpeciesCatalogue build(const assets::DigimonTable& digimon,
                                const assets::RaiseTable& raise, TableResolver& resolver);

  // A modelled species with no move of its own and no reference stats of its own learns and equips
  // from its stand-in's list (assets::standInRow).
  void borrowMoves(const assets::DigimonTable& digimon,
                   const std::function<bool(Species)>& hasOwnReference);

  // The species with this index, or nullptr.
  [[nodiscard]] const SpeciesData* species(Species species) const;

  // The level of a species; Level::None for an unknown one.
  [[nodiscard]] Level levelOf(Species species) const;

  // The index of the species with this id.
  [[nodiscard]] std::optional<Species> find(std::string_view id) const;

  // The id of a species, or an empty text for an unknown one.
  [[nodiscard]] std::string_view idOf(Species species) const;

  // Every species index, ascending.
  [[nodiscard]] std::vector<Species> allSpecies() const;

  // Bones in the species table; no evolution or chart leads to a species without them.
  [[nodiscard]] bool drawable(Species species) const { return modelled_.contains(species); }

private:
  std::map<Species, SpeciesData> species_;
  std::map<std::string, Species, std::less<>> byId_;
  std::set<Species> modelled_;
};

} // namespace dwe::game::evolution
