#include <doctest/doctest.h>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

#include "camera/RideLook.hpp"

using dwe::app::RideLook;

TEST_CASE("the camera eases ahead of a ridden figure and back to the player") {
  constexpr glm::vec3 Ahead{300.0F, 0.0F, -600.0F};
  RideLook look;
  const glm::vec3 first = look.settle(Ahead, 1.0 / 60.0);
  CHECK(glm::length(first) > 0.0F);
  CHECK(glm::length(first) < glm::length(Ahead) / 4.0F);
  CHECK(glm::distance(look.settle(Ahead, 2.0), Ahead) < 1.0F);
  CHECK(glm::length(look.settle(glm::vec3{0.0F}, 2.0)) < 1.0F);
}

TEST_CASE("a map just entered looks at the player at once") {
  RideLook look;
  look.settle({300.0F, 0.0F, 0.0F}, 1.0);
  look.reset();
  CHECK(look.settle(glm::vec3{0.0F}, 0.1) == glm::vec3{0.0F});
}
