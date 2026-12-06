#pragma once

#include <Field.hpp>
#include <PoopAdapter.hpp>

#include <glm/vec2.hpp>

#include <optional>
#include <string>

#include "care/field/CareBins.hpp"

namespace dwe::app {

class FieldFeature;

// What the action key would do next to the player: scoop the nearest pile, or empty the bag into
// the nearest bin; and where its prompt shows on the window.
class CareTarget {
public:
  void clear();
  // The nearest pile when the player can scoop, else the nearest bin when the bag holds any.
  void find(const game::field::Field& field, session::PoopAdapter& poop, const CareBins& bins,
            bool scoops, bool throws);
  // Puts the prompt over the pile or the bin; off the window (-1) without one.
  void place(FieldFeature& scene);
  [[nodiscard]] const std::optional<game::partner::Tile>& pile() const { return pile_; }
  [[nodiscard]] const game::carer::TrashBin* bin() const { return bin_; }
  [[nodiscard]] const std::string& prompt() const { return prompt_; }
  [[nodiscard]] glm::vec2 at() const { return at_; }

private:
  std::optional<game::partner::Tile> pile_;
  const game::carer::TrashBin* bin_ = nullptr;
  std::string prompt_;
  glm::vec2 at_{-1.0F};
};

} // namespace dwe::app
