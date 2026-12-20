#pragma once

#include <Field.hpp>
#include <PoopAdapter.hpp>

#include <glm/vec2.hpp>

#include <optional>
#include <string>

#include "care/field/CareBins.hpp"
#include "care/field/CareHint.hpp"

namespace dwe::app {

class FieldFeature;

// How far from the player a pile or a bin is in reach: the action key's, or the scoop key's longer
// one.
struct CareReach {
  float pile = 120.0F;
  float bin = 170.0F;
};
inline constexpr CareReach ScoopKeyReach{.pile = 260.0F, .bin = 300.0F};

// What the action key would do next to the player: scoop the nearest pile, or empty the bag into
// the nearest bin; and where its prompt shows on the window. With no prompt, the hint points on.
class CareTarget {
public:
  // Clears the prompt and the hint.
  void clear();
  // The nearest pile when the player can scoop, else the nearest bin when the bag holds any.
  void find(const game::field::Field& field, session::PoopAdapter& poop, const CareBins& bins,
            bool scoops, bool throws, CareReach reach = {});
  // Puts the prompt over the pile or the bin, off the window (-1) without one, and the hint's
  // arrow.
  void place(FieldFeature& scene);
  [[nodiscard]] auto& hint(this auto& self) { return self.hint_; }
  [[nodiscard]] const std::optional<game::partner::Tile>& pile() const { return pile_; }
  [[nodiscard]] const game::carer::TrashBin* bin() const { return bin_; }
  [[nodiscard]] const std::string& prompt() const { return prompt_; }
  [[nodiscard]] glm::vec2 at() const { return at_; }

private:
  std::optional<game::partner::Tile> pile_;
  const game::carer::TrashBin* bin_ = nullptr;
  std::string prompt_;
  glm::vec2 at_{-1.0F};
  CareHint hint_;
};

} // namespace dwe::app
