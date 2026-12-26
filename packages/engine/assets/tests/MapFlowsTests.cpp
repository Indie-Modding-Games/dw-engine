#include <AssetsImage.hpp>
#include <MapFallFoot.hpp>
#include <MapLayers.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <vector>

using dwe::assets::fallFoot;
using dwe::assets::Image;
using dwe::assets::MapFlow;
using dwe::assets::parseMapLayers;

TEST_CASE("a layers.yaml says how its falls and whirls go") {
  const auto layers = parseMapLayers("hours: {day: {picture: day}}\n"
                                     "flows:\n"
                                     "  mask: seen\n"
                                     "  falls: [{picture: fall, box: [8, 9, 60, 120], speed: 90}]\n"
                                     "  whirls: [{centre: [200, 100], radius: [50, 30],"
                                     " eye: [200, 110], speed: -0.1}]\n");
  REQUIRE_MESSAGE(layers.has_value(), (layers ? "" : layers.error().message));
  REQUIRE(layers->flows.has_value());
  CHECK(layers->flows->mask == "seen");
  REQUIRE(layers->flows->list.size() == 2);
  const auto& fall = layers->flows->list.front();
  CHECK(fall.length == 120.0F);
  CHECK_FALSE(fall.whirl.has_value());
  const auto& pool = layers->flows->list.back();
  CHECK(pool.position == glm::vec2{150.0F, 70.0F});
  CHECK(pool.size == glm::vec2{100.0F, 60.0F});
  CHECK(pool.speed == -0.1F);
  REQUIRE(pool.whirl.has_value());
  CHECK(pool.whirl->eye == glm::vec2{200.0F, 110.0F});
}

TEST_CASE("falls and whirls that cannot be are told") {
  const auto failure = [](std::string_view flows) {
    const auto layers = parseMapLayers(
        std::format("hours: {{day: {{picture: day}}}}\nflows: {{mask: seen{}}}\n", flows));
    return layers ? "" : layers.error().message;
  };
  CHECK(failure("").contains("1 to 16"));
  std::string many = ", falls: [";
  for (int fall = 0; fall < 17; ++fall) {
    many += "{picture: fall, box: [0, 0, 9, 9], speed: 1},";
  }
  CHECK(failure(many + "]").contains("17"));
  CHECK(failure(", whirls: [{centre: [9, 9], radius: [0, 9], speed: 0.1}]").contains("over 0"));
  CHECK(failure(", whirls: [{centre: [9, 9], radius: [9, 9], eye: [9, 20], speed: 0.1}]")
            .contains("inside its rim"));
}

TEST_CASE("the foot of a fall is the line its columns end on") {
  Image mask{.width = 40, .height = 40, .pixels = std::vector<std::byte>(40 * 40 * 4)};
  // Ten columns that end one lower each two, and one that something hides from half way.
  for (std::size_t column = 10; column < 20; ++column) {
    const std::size_t end = column == 15 ? 12 : 30 + ((column - 10) / 2);
    for (std::size_t row = 4; row < end; ++row) {
      mask.pixels[((row * 40) + column) * 4] = std::byte{255};
    }
  }
  const MapFlow fall{.position = {4.0F, 1.0F}, .size = {10.0F, 18.0F}};
  const auto foot = fallFoot(mask, 2.0F, fall);
  REQUIRE(foot.has_value());
  CHECK(foot->left.x == doctest::Approx(5.0F));
  CHECK(foot->right.x == doctest::Approx(10.0F));
  CHECK(foot->left.y == doctest::Approx(15.0F).epsilon(0.03));
  CHECK(foot->right.y == doctest::Approx(17.0F).epsilon(0.03));
  CHECK_FALSE(fallFoot(Image{.width = 40, .height = 40, .pixels = std::vector<std::byte>(6400)},
                       2.0F, fall));
}
