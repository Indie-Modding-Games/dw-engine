#include <ModelData.hpp>

#include <doctest/doctest.h>
#include <glm/gtc/matrix_transform.hpp>

#include <array>
#include <initializer_list>
#include <optional>

#include "map/PropCrown.hpp"

namespace dwe::app {

namespace {

assets::ModelPrimitive pointsAt(std::initializer_list<glm::vec3> points) {
  assets::ModelPrimitive primitive;
  for (const glm::vec3 point : points) {
    primitive.vertices.push_back({.position = point});
  }
  return primitive;
}

} // namespace

TEST_CASE("a prop's crown is its upper half, without the shadow it stands on") {
  assets::ModelData bin;
  bin.primitives = {
      pointsAt({{-40.0F, 0.0F, -40.0F}, {40.0F, 90.0F, -30.0F}, {-20.0F, 140.0F, 30.0F}}),
      pointsAt({{-80.0F, 1.0F, -80.0F}, {80.0F, 1.0F, 80.0F}})};
  const std::optional<PropCrown> crown = crownOf(bin);
  REQUIRE(crown.has_value());
  CHECK(crown->low == glm::vec3{-20.0F, 90.0F, -30.0F});
  CHECK(crown->high == glm::vec3{40.0F, 140.0F, 30.0F});

  const std::array<glm::vec3, 4> top =
      crown->topAt(glm::translate(glm::mat4{1.0F}, {100.0F, 5.0F, 200.0F}));
  CHECK(top.front() == glm::vec3{80.0F, 145.0F, 170.0F});
  CHECK(top.back() == glm::vec3{140.0F, 145.0F, 230.0F});
}

TEST_CASE("a model without vertices has no crown") {
  CHECK_FALSE(crownOf(assets::ModelData{}).has_value());
}

} // namespace dwe::app
