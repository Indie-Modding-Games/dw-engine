#include <FlingScroller.hpp>
#include <TouchScrollConstants.hpp>
#include <UiTouchFling.hpp>

#include <algorithm>

namespace dwe::ui {
namespace {

class FlingTarget final : public input::touch::ScrollTarget {
public:
  explicit FlingTarget(TouchScrollTarget& target) : target_{&target} {}

  [[nodiscard]] float offset() const override { return target_->offset(); }
  [[nodiscard]] float maxOffset() const override { return target_->maxOffset(); }
  void scrollTo(float offset) override { target_->scrollTo(offset); }

private:
  TouchScrollTarget* target_;
};

} // namespace

struct TouchFling::Impl {
  input::touch::FlingScroller scroller{RmlFlingTuning};
};

TouchFling::TouchFling() : impl_{std::make_unique<Impl>()} {}

TouchFling::~TouchFling() = default;

void TouchFling::press(TouchScrollTarget& target, float x, float y, float dpRatio, double now) {
  input::touch::FlingTuning tuning = RmlFlingTuning;
  tuning.dragThreshold *= dpRatio;
  impl_->scroller = input::touch::FlingScroller{tuning};
  impl_->scroller.press(FlingTarget{target}, {.along = y, .across = x}, now);
}

TouchDrag TouchFling::move(TouchScrollTarget& target, float x, float y, double now) {
  FlingTarget fling{target};
  return static_cast<TouchDrag>(impl_->scroller.move(fling, {.along = y, .across = x}, now));
}

void TouchFling::release(double now) {
  impl_->scroller.release(now);
}

void TouchFling::coast(TouchScrollTarget& target, float seconds) {
  FlingTarget fling{target};
  impl_->scroller.coast(fling, seconds);
}

void TouchFling::stopFling() {
  impl_->scroller.stopFling();
}

void TouchFling::stop() {
  impl_->scroller.stop();
}

bool TouchFling::pressed() const {
  return impl_->scroller.pressed();
}

bool dragsItself(std::string_view tag) {
  return std::ranges::any_of(SelfDraggingTagPrefixes,
                             [&](std::string_view prefix) { return tag.starts_with(prefix); }) ||
         std::ranges::find(SelfDraggingTags, tag) != SelfDraggingTags.end();
}

static_assert(static_cast<int>(TouchDrag::Continued) ==
              static_cast<int>(input::touch::DragStep::Continued));

} // namespace dwe::ui
