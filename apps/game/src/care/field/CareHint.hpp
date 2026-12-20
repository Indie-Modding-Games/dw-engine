#pragma once

#include <Field.hpp>
#include <PoopAdapter.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <optional>
#include <string>
#include <string_view>

#include "care/field/CareBins.hpp"

namespace dwe::app {

class FieldFeature;

// The field hint of the poop kit: an arrow on a ring around the player toward the nearest pile of
// the map while the bag has room, else toward the nearest bin while the bag holds any.
struct CareHintView {
  // "pile", "bin" or empty.
  std::string kind;
  // The arrow's place, as fractions of the window; off the window (-1) without a hint.
  glm::vec2 at{-1.0F};
  // The direction on the window, in degrees clockwise from the right.
  float angle = 0.0F;
};

struct CareBag {
  std::int32_t held = 0;
  std::int32_t capacity = 0;
};

// What the hint points toward: a pile while the bag has room and the map has one, else a bin while
// the bag holds any and the map has one; empty otherwise.
[[nodiscard]] std::string_view careHintKind(CareBag bag, bool pileOnMap, bool binOnMap);

class CareHint {
public:
  void clear();
  void find(const game::field::Field& field, session::PoopAdapter& poop, const CareBins& bins,
            CareBag bag);
  void place(FieldFeature& scene);
  [[nodiscard]] const CareHintView& view() const { return view_; }

private:
  std::optional<glm::vec3> to_;
  CareHintView view_;
};

} // namespace dwe::app
