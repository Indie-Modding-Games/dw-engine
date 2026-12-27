#include <AssetsImage.hpp>
#include <MapLayers.hpp>
#include <MapStander.hpp>

#include <doctest/doctest.h>
#include <map/PieceOpenings.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "RoomCamera.hpp"

using dwe::assets::Image;
using dwe::assets::MapPiece;
using namespace dwe::render;

namespace {

// Somebody in the middle of the room, and where the picture has them.
struct Walker {
  MapCamera camera{mapCameraDesc(testing::roomCamera)};
  MapStander stander{.feet = glm::vec3{0.0F}, .width = 160.0F, .height = 340.0F};
  BackgroundPoint feet = *camera.projectToBackground(stander.feet);
  glm::vec2 top = camera.projectToBackground({0.0F, stander.height, 0.0F})->pixel;
  PieceOpenings openings;

  void put(glm::vec2 middle, glm::vec2 size, float nearer, std::uint8_t alpha = 255) {
    const Image leaf{.width = 1,
                     .height = 1,
                     .pixels = {std::byte{0}, std::byte{0}, std::byte{0}, std::byte{alpha}}};
    openings.add({{.origin = middle - (size * 0.5F), .size = size},
                  leaf,
                  {.origin = {}, .size = {1.0F, 1.0F}}},
                 feet.viewDepth - nearer);
  }
  void wait(double seconds, std::optional<MapStander> player,
            std::optional<MapStander> partner = std::nullopt) {
    openings.update(seconds, {player, partner}, camera);
  }
  [[nodiscard]] glm::vec2 chest() const { return (feet.pixel + top) * 0.5F; }
  // How much of all of them together is over the chest.
  [[nodiscard]] float leftTogether(std::size_t pieces) const {
    float seen = 1.0F;
    for (std::size_t piece = 0; piece < pieces; ++piece) {
      seen *= 1.0F - openings.leftAt(piece, chest());
    }
    return 1.0F - seen;
  }
};

} // namespace

TEST_CASE("a crown over the player's head opens round them and closes behind them") {
  Walker walker;
  walker.put(walker.top, {120.0F, 120.0F}, 400.0F);
  walker.wait(0.0, std::nullopt);
  CHECK_FALSE(walker.openings.opened(0));
  walker.wait(0.1, walker.stander);
  const float opening = walker.openings.leftAt(0, walker.chest());
  CHECK(opening > 0.4F);
  CHECK(opening < 1.0F);
  walker.wait(0.15, walker.stander);
  CHECK(walker.openings.leftAt(0, walker.chest()) == doctest::Approx(0.4F));
  CHECK(walker.openings.leftAt(0, walker.chest() + glm::vec2{ClearRadius, 0.0F}) ==
        doctest::Approx(1.0F));
  walker.wait(0.1, std::nullopt);
  CHECK(walker.openings.opened(0));
  walker.wait(0.16, std::nullopt);
  CHECK_FALSE(walker.openings.opened(0));
}

TEST_CASE("a map that starts behind a crown shows it open") {
  Walker walker;
  walker.put(walker.top, {120.0F, 120.0F}, 400.0F);
  walker.wait(0.0, walker.stander);
  CHECK(walker.openings.leftAt(0, walker.chest()) == doctest::Approx(0.4F));
}

TEST_CASE("what hides nobody stays whole") {
  Walker walker;
  SUBCASE("farther than the player") {
    walker.put(walker.top, {120.0F, 120.0F}, -400.0F);
  }
  SUBCASE("at the same place") {
    walker.put(walker.top, {120.0F, 120.0F}, 30.0F);
  }
  SUBCASE("grass at the feet") {
    walker.put(walker.feet.pixel, {120.0F, 10.0F}, 400.0F);
  }
  SUBCASE("beside") {
    walker.put(walker.top + glm::vec2{120.0F, 0.0F}, {60.0F, 60.0F}, 400.0F);
  }
  SUBCASE("the empty part of its picture") {
    walker.put(walker.top, {120.0F, 120.0F}, 400.0F, 0);
  }
  walker.wait(1.0, walker.stander);
  CHECK_FALSE(walker.openings.opened(0));
}

TEST_CASE("the grass before somebody opens with the crown that hides them") {
  Walker walker;
  walker.put(walker.top, {120.0F, 60.0F}, 400.0F);
  walker.put(walker.feet.pixel, {120.0F, 10.0F}, 400.0F);
  walker.put(walker.feet.pixel, {120.0F, 10.0F}, -400.0F);
  walker.wait(1.0, walker.stander);
  CHECK(walker.openings.opened(0));
  CHECK(walker.openings.opened(1));
  CHECK_FALSE(walker.openings.opened(2));
}

TEST_CASE("three crowns, one over another, leave no more together than one") {
  Walker walker;
  for (const float nearer : {300.0F, 400.0F, 500.0F}) {
    walker.put(walker.top, {160.0F, 160.0F}, nearer);
  }
  walker.wait(1.0, walker.stander);
  CHECK(walker.leftTogether(3) == doctest::Approx(0.4F));
}

TEST_CASE("the partner is seen too, wherever the player is") {
  Walker walker;
  walker.put(walker.top, {120.0F, 120.0F}, 400.0F);
  MapStander away = walker.stander;
  away.feet.x += 1500.0F;
  walker.wait(1.0, away);
  CHECK_FALSE(walker.openings.opened(0));
  walker.wait(1.0, away, walker.stander);
  CHECK(walker.openings.leftAt(0, walker.chest()) == doctest::Approx(0.4F));
}

TEST_CASE("only scenery that is always there may open") {
  CHECK(mayOpen(MapPiece{}));
  MapPiece piece;
  SUBCASE("a door") {
    piece.tie.object = 3;
  }
  SUBCASE("what the story shows") {
    piece.tie.after = 40;
  }
  SUBCASE("what the story moves") {
    piece.trigger = 40;
  }
  SUBCASE("what faces a place") {
    piece.faces = "vane";
  }
  SUBCASE("a light") {
    piece.glow = true;
  }
  SUBCASE("what comes at night") {
    piece.hours = {false, false, true};
  }
  SUBCASE("steam") {
    piece.move = dwe::assets::MapPieceMove::Turn;
  }
  CHECK_FALSE(mayOpen(piece));
}

TEST_CASE("a piece hides as much as its picture has there") {
  // The left half is leaves, in the right half of the sheet.
  Image sheet{.width = 4, .height = 1, .pixels = std::vector<std::byte>(16, std::byte{0})};
  sheet.pixels[11] = std::byte{255};
  const PieceCover cover{{.origin = {100.0F, 50.0F}, .size = {40.0F, 20.0F}},
                         sheet,
                         {.origin = {0.5F, 0.0F}, .size = {0.5F, 1.0F}}};
  CHECK(cover.over({.origin = {100.0F, 50.0F}, .size = {16.0F, 16.0F}}) == doctest::Approx(1.0F));
  CHECK(cover.over({.origin = {124.0F, 50.0F}, .size = {16.0F, 16.0F}}) == doctest::Approx(0.0F));
  CHECK(cover.over({.origin = {92.0F, 50.0F}, .size = {16.0F, 16.0F}}) == doctest::Approx(0.5F));
  CHECK(cover.over({.origin = {0.0F, 0.0F}, .size = {16.0F, 16.0F}}) == 0.0F);
}
