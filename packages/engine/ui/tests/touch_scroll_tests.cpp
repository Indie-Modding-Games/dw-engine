#include <dwe/input/touch/scroll/fling_scroller.hpp>

#include <doctest/doctest.h>

#include <cmath>

#include "touch_scroll/touch_scroll_constants.hpp"

namespace dwe::ui {
namespace {

using input::touch::DragStep;
using input::touch::FlingScroller;

class List final : public input::touch::ScrollTarget {
public:
  List(float offset, float most) : offset_(offset), most_(most) {}
  [[nodiscard]] float offset() const override { return offset_; }
  [[nodiscard]] float maxOffset() const override { return most_; }
  void scrollTo(float offset) override { offset_ = offset; }

private:
  float offset_;
  float most_;
};

struct Finger {
  FlingScroller scroller{RmlFlingTuning};
  List list{0.0F, 5000.0F};
  double now = 0.0;

  void press(float x, float y) { scroller.press(list, {.along = y, .across = x}, now); }
  DragStep move(float x, float y, double seconds = 0.01) {
    now += seconds;
    return scroller.move(list, {.along = y, .across = x}, now);
  }
  void release(double restSeconds = 0.0) {
    now += restSeconds;
    scroller.release(now);
  }
  void flick() {
    press(100.0F, 800.0F);
    for (int i = 1; i <= 5; ++i) {
      move(100.0F, 800.0F - (30.0F * static_cast<float>(i)));
    }
  }
};

} // namespace

TEST_CASE(
    "a list drag starts past 10 dp and only when the finger goes more up or down than across") {
  Finger finger;
  finger.press(100.0F, 500.0F);
  CHECK(finger.move(100.0F, 509.0F) == DragStep::None);
  CHECK(finger.move(115.0F, 512.0F) == DragStep::None);
  CHECK(finger.move(105.0F, 512.0F) == DragStep::Started);
  CHECK(finger.list.offset() == 0.0F);
}

TEST_CASE("a list follows each move of the finger, back from its top at once") {
  Finger finger;
  finger.list.scrollTo(20.0F);
  finger.press(100.0F, 500.0F);
  finger.move(100.0F, 550.0F);
  CHECK(finger.list.offset() == 0.0F);
  finger.move(100.0F, 540.0F);
  CHECK(finger.list.offset() == doctest::Approx(10.0F));
}

TEST_CASE("moves at the same instant scroll but leave the speed alone") {
  Finger finger;
  finger.press(100.0F, 500.0F);
  finger.move(100.0F, 480.0F);
  const float speed = finger.scroller.velocity();
  finger.move(100.0F, 470.0F, 0.0);
  CHECK(finger.list.offset() == doctest::Approx(30.0F));
  CHECK(finger.scroller.velocity() == speed);
}

TEST_CASE("a list flings only after a quick release of a fast enough drag") {
  Finger quick;
  quick.flick();
  quick.release(0.05);
  CHECK(quick.scroller.flinging());

  Finger rested;
  rested.flick();
  rested.release(0.09);
  CHECK_FALSE(rested.scroller.flinging());

  Finger slow;
  slow.press(100.0F, 800.0F);
  for (int i = 1; i <= 5; ++i) {
    slow.move(100.0F, 800.0F - (2.5F * static_cast<float>(i)) - 10.0F);
  }
  REQUIRE(std::abs(slow.scroller.velocity()) < 300.0F);
  slow.release();
  CHECK_FALSE(slow.scroller.flinging());
}

TEST_CASE("a list's fling is at most 8000 px/s and fades by e^(-4.5 t)") {
  Finger finger;
  finger.press(100.0F, 800.0F);
  finger.move(100.0F, 700.0F, 0.001);
  finger.move(100.0F, 600.0F, 0.001);
  finger.release();
  REQUIRE(finger.scroller.flinging());
  CHECK(finger.scroller.velocity() == 8000.0F);
  finger.scroller.coast(finger.list, 0.1F);
  CHECK(finger.scroller.velocity() == doctest::Approx(8000.0F * std::exp(-0.45F)));
}

TEST_CASE("a list's fling goes on to its end and stops on the step that cannot move") {
  Finger finger;
  finger.list = List{0.0F, 200.0F};
  finger.flick();
  finger.release();
  REQUIRE(finger.scroller.flinging());
  while (finger.list.offset() < 200.0F) {
    REQUIRE(finger.scroller.flinging());
    finger.scroller.coast(finger.list, 0.016F);
  }
  CHECK(finger.scroller.flinging());
  finger.scroller.coast(finger.list, 0.016F);
  CHECK_FALSE(finger.scroller.flinging());
}

TEST_CASE("a fading list fling stops under 30 px/s") {
  Finger finger;
  finger.flick();
  finger.release();
  REQUIRE(finger.scroller.flinging());
  while (finger.scroller.flinging()) {
    CHECK(std::abs(finger.scroller.velocity()) >= 30.0F);
    finger.scroller.coast(finger.list, 0.016F);
  }
}

} // namespace dwe::ui
