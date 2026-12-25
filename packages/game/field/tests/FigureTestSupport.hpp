#pragma once

#include <Field.hpp>
#include <FigureStore.hpp>
#include <Figures.hpp>
#include <MapDocument.hpp>
#include <SceneWorld.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <utility>

#include "FieldTestSupport.hpp"
#include "fixture.hpp"

namespace dwe::game::field::testing {

inline constexpr std::int32_t FigureRadius = 150;
inline constexpr std::int32_t FigureSection = 128;
// The stick away from the camera.
inline constexpr glm::vec2 Away{0.0F, 1.0F};

inline assets::MapFigure crateAt(std::int32_t x, std::int32_t z) {
  assets::MapFigure crate;
  crate.id = "crate";
  crate.model = "figure/crate";
  crate.position = {x, 0, z};
  crate.radius = FigureRadius;
  crate.section = FigureSection;
  crate.pace = 50;
  return crate;
}

// The plain room with one crate 1000 ahead of the camera's far side: the original's z grows away.
inline MapDocument roomWith(assets::MapFigure figure) {
  MapDocument map = roomMap("room");
  map.figures.push_back(std::move(figure));
  return map;
}

// Moves the figure asked for, as the game does after each tick.
inline void moveAsked(Field& field) {
  if (const auto push = field.stage().pushes().takeAsked()) {
    CHECK(field.stage().figures().slideTo(push->figure, push->point));
  }
}

struct CrateField {
  explicit CrateField(assets::MapFigure figure = crateAt(0, 1000))
      : map(roomWith(std::move(figure))) {
    field.stage().figures().setStore(&store);
    field.enterMapAt(map, at(0.0F, 0.0F));
  }

  [[nodiscard]] glm::vec3 crate() const { return field.stage().figures().all().front().position; }
  [[nodiscard]] bool blockedAt(float x, float z) const {
    return field.terrain().collision().isBlocked(assets::collisionCellAt({x, 0.0F, z}));
  }

  FigureStore store;
  scene::World world;
  Field field{world, originalRules()};
  MapDocument map;
  std::int32_t key = assets::figureKeyOf("crate");
};

} // namespace dwe::game::field::testing
