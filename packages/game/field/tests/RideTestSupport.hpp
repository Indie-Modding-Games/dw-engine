#pragma once

#include <Field.hpp>
#include <FigureRide.hpp>
#include <MapDocument.hpp>

#include <cstdint>
#include <optional>

#include "FigureTestSupport.hpp"

namespace dwe::game::field::testing {

inline constexpr std::int32_t LeapLanded = 161;
inline constexpr std::int32_t Seat = 300;
inline constexpr std::uint32_t SittingClip = 9;

// A crate 1000 ahead, ridden two squares of 400 one way and one the other, as high as it is wide.
inline assets::MapFigure riddenCrate() {
  assets::MapFigure crate = crateAt(0, 1000);
  crate.hop = 200;
  crate.ride = {.seat = {0, -Seat, 0},
                .clip = SittingClip,
                .steps = {{400, 800}, {-400, 800}, {800, 400}, {-800, 400}},
                .mark = "figure/mark",
                .chosen = "figure/chosen",
                .section = LeapLanded};
  return crate;
}

struct RideRoom : CrateField {
  explicit RideRoom(const assets::MapFigure& figure = riddenCrate()) : CrateField(figure) {
    field.enterMapAt(map, at(0.0F, -700.0F, Pi), at(0.0F, -300.0F));
  }

  [[nodiscard]] FigureRide& ride() { return field.stage().ride(); }
  [[nodiscard]] glm::vec3 player() const { return field.actors().host().state().position; }
  [[nodiscard]] std::optional<glm::ivec2> chosen() {
    const RideMark* mark = ride().marks().chosen();
    return mark != nullptr ? std::optional{mark->point} : std::nullopt;
  }

  // One tick with an input, moving what is asked as the game does.
  void tick(const FieldInput& input = {}) {
    field.actors().host().setInput(input);
    field.tick(Tick);
    moveAsked(field);
  }
  void press(glm::vec2 stick) {
    tick({.stick = stick});
    tick();
  }
};

} // namespace dwe::game::field::testing
