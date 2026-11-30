#include <dwe/input/touch/scroll/fling_scroller.hpp>

#include <doctest/doctest.h>

namespace dwe::input::touch {
namespace {

constexpr double Frame = 0.016;

constexpr FlingTuning ListTuning{
    .dragThreshold = 24.0F,
    .anchor = DragAnchor::Press,
    .speedWindow = SpeedWindow::SinceLastMove,
    .minSampleSeconds = 1.0F / 240.0F,
    .keptSpeed = 0.4F,
    .maxDragSpeed = 7000.0F,
    .maxRestSeconds = 1.0e9F,
    .minFlingSpeed = 30.0F,
    .maxFlingSpeed = 7000.0F,
    .decayPerSecond = 3.5F,
    .stopSpeed = 30.0F,
    .stopAtEdge = true,
};

constexpr FlingTuning withThreshold(float threshold) {
  FlingTuning tuning = ListTuning;
  tuning.dragThreshold = threshold;
  return tuning;
}

class Area final : public ScrollTarget {
public:
  Area(float offset, float most) : offset_(offset), most_(most) {}
  [[nodiscard]] float offset() const override { return offset_; }
  [[nodiscard]] float maxOffset() const override { return most_; }
  void scrollTo(float offset) override { offset_ = offset; }

private:
  float offset_;
  float most_;
};

struct Finger {
  FlingScroller scroller;
  Area area;
  double now = 0.0;

  void press(float y) { scroller.press(area, {.along = y}, now); }
  DragStep move(float y) {
    now += Frame;
    return scroller.move(area, {.along = y}, now);
  }
  void release() { scroller.release(now); }
};

} // namespace

TEST_CASE("a touch is a tap until the finger moves past the threshold") {
  Finger finger{.scroller = FlingScroller{withThreshold(20.0F)}, .area = Area{100.0F, 1000.0F}};
  finger.press(500.0F);
  CHECK(finger.move(510.0F) == DragStep::None);
  CHECK_FALSE(finger.scroller.dragging());
  CHECK(finger.move(490.0F) == DragStep::None);
  CHECK(finger.move(470.0F) == DragStep::Started);
  CHECK(finger.scroller.dragging());
  // The finger went up by 30: the content moves with it.
  CHECK(finger.area.offset() == doctest::Approx(130.0F));
  CHECK(finger.move(460.0F) == DragStep::Continued);
}

TEST_CASE("a release without a drag does not fling and keeps the tap") {
  Finger finger{.scroller = FlingScroller{ListTuning}, .area = Area{0.0F, 1000.0F}};
  finger.press(100.0F);
  CHECK(finger.move(103.0F) == DragStep::None);
  finger.release();
  CHECK_FALSE(finger.scroller.flinging());
  finger.scroller.coast(finger.area, 0.016F);
  CHECK(finger.area.offset() == 0.0F);
}

TEST_CASE("a flick flings, slows down and stops at the end") {
  Finger finger{.scroller = FlingScroller{withThreshold(10.0F)}, .area = Area{0.0F, 5000.0F}};
  finger.press(800.0F);
  float y = 800.0F;
  for (int i = 0; i < 6; ++i) {
    y -= 40.0F;
    finger.move(y);
  }
  finger.release();
  REQUIRE(finger.scroller.flinging());
  const float released = finger.area.offset();
  CHECK(released == doctest::Approx(240.0F));
  finger.scroller.coast(finger.area, 0.016F);
  const float first = finger.area.offset() - released;
  CHECK(first > 0.0F);
  int frames = 0;
  while (finger.scroller.flinging()) {
    const float before = finger.area.offset();
    finger.scroller.coast(finger.area, 0.016F);
    CHECK(finger.area.offset() >= before);
    REQUIRE(++frames < 2000);
  }
  CHECK(finger.area.offset() > released + first);

  Finger edge{.scroller = FlingScroller{withThreshold(10.0F)}, .area = Area{0.0F, 100.0F}};
  edge.press(800.0F);
  for (int i = 1; i <= 6; ++i) {
    edge.move(800.0F - (40.0F * static_cast<float>(i)));
  }
  edge.release();
  edge.area.scrollTo(95.0F);
  edge.scroller.coast(edge.area, 0.5F);
  CHECK(edge.area.offset() == doctest::Approx(100.0F));
  CHECK_FALSE(edge.scroller.flinging());
}

TEST_CASE("holding the finger still before lifting it kills the fling") {
  Finger finger{.scroller = FlingScroller{withThreshold(10.0F)}, .area = Area{0.0F, 5000.0F}};
  finger.press(800.0F);
  finger.move(700.0F);
  finger.move(600.0F);
  for (int i = 0; i < 20; ++i) {
    finger.move(600.0F);
  }
  finger.release();
  CHECK_FALSE(finger.scroller.flinging());
}

TEST_CASE("a new press stops the fling") {
  Finger finger{.scroller = FlingScroller{withThreshold(10.0F)}, .area = Area{0.0F, 5000.0F}};
  finger.press(800.0F);
  for (int i = 1; i <= 6; ++i) {
    finger.move(800.0F - (40.0F * static_cast<float>(i)));
  }
  finger.release();
  REQUIRE(finger.scroller.flinging());
  finger.press(300.0F);
  CHECK_FALSE(finger.scroller.flinging());
  CHECK(finger.scroller.pressed());
}

TEST_CASE("anchored at the press, a finger back from past the edge leaves the content there") {
  Finger finger{.scroller = FlingScroller{withThreshold(10.0F)}, .area = Area{20.0F, 1000.0F}};
  finger.press(500.0F);
  finger.move(550.0F);
  CHECK(finger.area.offset() == 0.0F);
  finger.move(540.0F);
  CHECK(finger.area.offset() == 0.0F);
  finger.move(520.0F);
  CHECK(finger.area.offset() == doctest::Approx(0.0F));
  finger.move(510.0F);
  CHECK(finger.area.offset() == doctest::Approx(10.0F));
}

TEST_CASE("stopFling leaves a drag in progress alone") {
  Finger finger{.scroller = FlingScroller{withThreshold(10.0F)}, .area = Area{0.0F, 1000.0F}};
  finger.press(500.0F);
  finger.move(450.0F);
  finger.scroller.stopFling();
  CHECK(finger.scroller.dragging());
  finger.scroller.stop();
  CHECK_FALSE(finger.scroller.pressed());
  CHECK(finger.scroller.velocity() == 0.0F);
}

} // namespace dwe::input::touch
