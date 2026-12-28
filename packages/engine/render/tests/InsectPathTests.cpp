#include <MapInsects.hpp>

#include <doctest/doctest.h>
#include <map/InsectPath.hpp>

#include <algorithm>
#include <array>
#include <cmath>

using dwe::assets::MapInsectKind;
using dwe::assets::MapInsects;
using dwe::render::insectAt;

namespace {

constexpr double FrameLength = 1.0 / 60.0;
constexpr int Frames = 60 * 180;
constexpr std::array Kinds{MapInsectKind::Moth, MapInsectKind::Fly, MapInsectKind::Butterfly,
                           MapInsectKind::Dragonfly, MapInsectKind::Bat};

MapInsects groupOf(MapInsectKind kind) {
  return {.kind = kind,
          .at = {210.0F, 96.0F},
          .reach = {30.0F, 20.0F},
          .count = 3,
          .rests = {{200.0F, 100.0F}, {214.0F, 90.0F}, {220.0F, 104.0F}, {196.0F, 88.0F}}};
}

} // namespace

TEST_CASE("an insect flies without a jump and stays within its reach") {
  for (const MapInsectKind kind : Kinds) {
    const MapInsects insects = groupOf(kind);
    for (int index = 0; index < insects.count; ++index) {
      glm::vec2 before = insectAt(insects, index, 0.0).pixel;
      float longest = 0.0F;
      float farthest = 0.0F;
      for (int frame = 1; frame <= Frames; ++frame) {
        const auto pose = insectAt(insects, index, frame * FrameLength);
        longest = std::max(longest, glm::length(pose.pixel - before));
        farthest = std::max(farthest, glm::length((pose.pixel - insects.at) / insects.reach));
        before = pose.pixel;
      }
      CAPTURE(static_cast<int>(kind));
      CHECK(longest < 5.0F);
      CHECK(longest > 0.3F);
      CHECK(farthest <= 1.001F);
      CHECK(farthest > 0.4F);
    }
  }
}

TEST_CASE("an insect sits still where it may, and no two of a group on one place") {
  for (const MapInsectKind kind : {MapInsectKind::Moth, MapInsectKind::Butterfly}) {
    const MapInsects insects = groupOf(kind);
    for (int index = 0; index < insects.count; ++index) {
      int sitting = 0;
      for (int frame = 0; frame < Frames; ++frame) {
        const auto pose = insectAt(insects, index, frame * FrameLength);
        if (pose.sits < 1.0F) {
          continue;
        }
        ++sitting;
        const auto rest = std::ranges::find_if(insects.rests, [&](glm::vec2 place) {
          return glm::length(place - pose.pixel) < 0.01F;
        });
        REQUIRE(rest != insects.rests.end());
        CHECK((rest - insects.rests.begin()) % insects.count == index);
      }
      CHECK(sitting > 60);
      CHECK(sitting < Frames * 2 / 3);
    }
  }
}

TEST_CASE("insects do not go in step, nor come round to the same way") {
  for (const MapInsectKind kind : Kinds) {
    const MapInsects insects = groupOf(kind);
    float apart = 0.0F;
    float later = 0.0F;
    for (int second = 0; second < 60; ++second) {
      const glm::vec2 here = insectAt(insects, 0, second).pixel;
      apart += glm::length(here - insectAt(insects, 1, second).pixel);
      later += glm::length(here - insectAt(insects, 0, second + 60.0).pixel);
    }
    CHECK(apart / 60.0F > 3.0F);
    CHECK(later / 60.0F > 3.0F);
    CHECK(insectAt(insects, 2, 12.5).pixel == insectAt(insects, 2, 12.5).pixel);
  }
}

TEST_CASE("the wings go up and down a little each frame") {
  const MapInsects insects = groupOf(MapInsectKind::Butterfly);
  float before = insectAt(insects, 0, 0.0).raise;
  float most = 0.0F;
  for (int frame = 1; frame <= Frames; ++frame) {
    const float raise = insectAt(insects, 0, frame * FrameLength).raise;
    most = std::max(most, std::abs(raise - before));
    before = raise;
  }
  CHECK(most > 0.2F);
  CHECK(most < 0.75F);
}
