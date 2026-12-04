#include "field/SpeciesBox.hpp"

#include <dwe/assets/digimon_table.hpp>

namespace dwe::app {

std::optional<FieldScene::SpeciesBox> speciesBoxOf(const assets::DigimonTable* table,
                                                   std::string_view species) {
  const assets::DigimonRow* row = table != nullptr ? table->find(species) : nullptr;
  if (row == nullptr) {
    return std::nullopt;
  }
  return FieldScene::SpeciesBox{.radius = static_cast<float>(row->radius),
                                .height = static_cast<float>(row->height)};
}

} // namespace dwe::app
