#include <RhiBindless.hpp>

#include <doctest/doctest.h>

#include "weather/FieldMist.hpp"
#include "weather/MistCover.hpp"

using dwe::app::mistCover;
using dwe::app::mistShare;
using dwe::app::MistTextures;
using dwe::app::shownOverMist;

namespace {

MistTextures greyMist(float peak, float night) {
  return {.back = dwe::rhi::TextureId{},
          .front = dwe::rhi::TextureId{},
          .soft = true,
          .backShare = mistShare(1.0F, night),
          .frontShare = mistShare(1.0F, night),
          .backPeak = peak,
          .frontPeak = peak};
}

} // namespace

TEST_CASE("a mist covers more the brighter it is and less by night") {
  CHECK(mistCover({}) == 0.0F);
  const float thick = mistCover(greyMist(1.0F, 0.0F));
  CHECK(thick <= 1.0F);
  CHECK(mistCover(greyMist(0.5F, 0.0F)) < thick);
  CHECK(mistCover(greyMist(1.0F, 1.0F)) < thick);
}

TEST_CASE("a character drawn over the mist loses half of itself at most") {
  CHECK(shownOverMist(0.0F) == 0.0F);
  CHECK(shownOverMist(0.5F) == 0.0F);
  for (const float cover : {0.6F, 0.8F, 1.0F}) {
    CAPTURE(cover);
    CHECK(cover * (1.0F - shownOverMist(cover)) == doctest::Approx(0.5F));
  }
}
