#include <dwe/input/touch/ds/ds_format.hpp>

#include <doctest/doctest.h>

namespace dwe::input::touch {

TEST_CASE("the DS format is on for a foldable's big screen upright with the hinge half open") {
  CHECK(dsTarget(1840, 2208, 145.0F) == 1.0F);
  CHECK(dsTarget(1840, 2208, 155.0F) == 0.0F);
  CHECK(dsTarget(1840, 2208, 20.0F) == 0.0F);
  CHECK(dsTarget(1080, 2092, 145.0F) == 0.0F);
  CHECK(dsTarget(2208, 1840, 145.0F) == 0.0F);
  CHECK(dsTarget(1840, 2208, -1.0F) == 0.0F);
}

TEST_CASE("the DS layout splits the window into the game, the hinge and the panel") {
  CHECK_FALSE(dsLayout(1840, 2208, 0.0F).active);
  const DsLayout layout = dsLayout(1840, 2208, 1.0F);
  REQUIRE(layout.active);
  CHECK(layout.gameHeight % 16 == 0);
  CHECK(layout.hingeTop == layout.gameHeight);
  CHECK(layout.panelTop == layout.hingeTop + layout.hingeHeight);
  CHECK(layout.panelTop + layout.panelHeight == 2208);
  CHECK(layout.gameHeight == doctest::Approx(layout.panelHeight).epsilon(0.02));
}

} // namespace dwe::input::touch
