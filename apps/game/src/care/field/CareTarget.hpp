#pragma once

#include <Field.hpp>
#include <PoopAdapter.hpp>
#include <TalkReach.hpp>

#include <glm/vec2.hpp>

#include <optional>
#include <span>
#include <string>

#include "care/field/CareBins.hpp"
#include "care/field/CareHint.hpp"

namespace dwe::app {

class FieldFeature;

// How far from the player a pile is in reach, and a bin past where one stopped against it stands
// (contactReach): the action key's, or the scoop key's longer one.
struct CareReach {
  float pile = 120.0F;
  float pastBin = 0.0F;
};
inline constexpr CareReach ScoopKeyReach{.pile = 260.0F, .pastBin = 100.0F};

// What the player can do now: scoop a pile, and throw away what the bag holds.
struct CareHands {
  bool scoops = false;
  CareBag bag;
};

// Where a mark clears these points of the window, one at least: the middle across, the highest up.
[[nodiscard]] glm::vec2 overPoints(std::span<const glm::vec2> points);

// What the action key would do next to the player: scoop the nearest pile, or empty the bag into
// the nearest bin; and where its prompt shows on the window. With no prompt, the hint points on.
class CareTarget {
public:
  // Clears the prompt and the hint.
  void clear();
  // The nearest pile when the player can scoop, else the nearest bin when the bag holds any; a
  // full bag looks for the bin first.
  void find(const game::field::Field& field, session::PoopAdapter& poop, const CareBins& bins,
            CareHands hands, CareReach reach = {});
  // Whether the action key is this target's and not the field's: a person the player talks to or
  // the cell it stands on goes before a bin.
  [[nodiscard]] bool takesConfirm(game::field::TalkReach::Interaction onField) const;
  // Puts the prompt over the top of the pile or the bin, off the window (-1) without one, and the
  // hint's arrow.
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
  std::string model_;
  glm::vec2 at_{-1.0F};
  CareHint hint_;
};

} // namespace dwe::app
