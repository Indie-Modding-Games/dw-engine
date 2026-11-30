// The finger scrolling of the first start's screen (touch_scroll.hpp): when a touch is a drag, how
// the content follows it and the coasting after a flick.

#include <doctest/doctest.h>

#include "touch_scroll.hpp"

namespace dwe::app::touch {

TEST_CASE("a touch is a tap until the finger moves past the threshold") {
  DragScroll drag{ScrollTuning{.thresholdPx = 20.0F}};
  drag.press(500.0F, 100.0F);
  CHECK_FALSE(drag.move(510.0F, 0.016F).has_value());
  CHECK_FALSE(drag.dragging());
  CHECK_FALSE(drag.move(490.0F, 0.016F).has_value());
  const auto target = drag.move(470.0F, 0.016F);
  REQUIRE(target.has_value());
  CHECK(drag.dragging());
  // The finger went up by 30: the content moves with it, the scroll grows by 30.
  CHECK(*target == doctest::Approx(130.0F));
}

TEST_CASE("a release without a drag does not coast and keeps the tap") {
  DragScroll drag;
  drag.press(100.0F, 0.0F);
  CHECK_FALSE(drag.move(103.0F, 0.016F).has_value());
  drag.release();
  CHECK_FALSE(drag.coasting());
  CHECK_FALSE(drag.coast(0.0F, 1000.0F, 0.016F).has_value());
}

TEST_CASE("a flick coasts, slows down and stops at the end") {
  DragScroll drag{ScrollTuning{.thresholdPx = 10.0F}};
  drag.press(800.0F, 0.0F);
  float y = 800.0F;
  for (int i = 0; i < 6; ++i) {
    y -= 40.0F; // 40 px every 16 ms: a fast flick
    drag.move(y, 0.016F);
  }
  drag.release();
  REQUIRE(drag.coasting());
  float scroll = 240.0F;
  const float first = *drag.coast(scroll, 5000.0F, 0.016F) - scroll;
  CHECK(first > 0.0F);
  scroll += first;
  int frames = 0;
  while (const auto next = drag.coast(scroll, 5000.0F, 0.016F)) {
    CHECK(*next >= scroll);
    scroll = *next;
    REQUIRE(++frames < 2000);
  }
  CHECK_FALSE(drag.coasting());
  CHECK(scroll > 240.0F + first);

  // Against the end of the content the coasting stops there.
  drag.press(800.0F, 0.0F);
  for (int i = 1; i <= 6; ++i) {
    drag.move(800.0F - 40.0F * static_cast<float>(i), 0.016F);
  }
  drag.release();
  const auto clamped = drag.coast(95.0F, 100.0F, 0.5F);
  REQUIRE(clamped.has_value());
  CHECK(*clamped == doctest::Approx(100.0F));
  CHECK_FALSE(drag.coasting());
}

TEST_CASE("holding the finger still before lifting it kills the coasting") {
  DragScroll drag{ScrollTuning{.thresholdPx = 10.0F}};
  drag.press(800.0F, 0.0F);
  drag.move(700.0F, 0.016F);
  drag.move(600.0F, 0.016F);
  for (int i = 0; i < 20; ++i) {
    drag.move(600.0F, 0.016F);
  }
  drag.release();
  CHECK_FALSE(drag.coasting());
}

TEST_CASE("a new press stops the coasting") {
  DragScroll drag{ScrollTuning{.thresholdPx = 10.0F}};
  drag.press(800.0F, 0.0F);
  for (int i = 1; i <= 6; ++i) {
    drag.move(800.0F - 40.0F * static_cast<float>(i), 0.016F);
  }
  drag.release();
  REQUIRE(drag.coasting());
  drag.press(300.0F, 50.0F);
  CHECK_FALSE(drag.coasting());
  CHECK(drag.pressed());
}

} // namespace dwe::app::touch
