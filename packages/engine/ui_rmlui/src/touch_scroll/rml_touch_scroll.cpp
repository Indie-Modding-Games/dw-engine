#include "rml_touch_scroll.hpp"

#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ID.h>

#include <cmath>
#include <utility>

namespace dwe::ui {
namespace {

class RmlScrollTarget final : public TouchScrollTarget {
public:
  explicit RmlScrollTarget(Rml::Element& element) : element_(&element) {}

  [[nodiscard]] float offset() const override { return element_->GetScrollTop(); }
  [[nodiscard]] float maxOffset() const override {
    return element_->GetScrollHeight() - element_->GetClientHeight();
  }
  void scrollTo(float offset) override { element_->SetScrollTop(offset); }

private:
  Rml::Element* element_;
};

// The list the game moves by itself: the finger turns its wheel once every so many dp.
constexpr const char* DragWheelAttribute = "drag-wheel";
constexpr float WheelDragRange = 100000.0F;

class WheelDragTarget final : public TouchScrollTarget {
public:
  WheelDragTarget(Rml::Element& element, float& offset) : element_(&element), offset_(&offset) {}

  [[nodiscard]] float offset() const override { return *offset_; }
  [[nodiscard]] float maxOffset() const override { return WheelDragRange; }
  void scrollTo(float offset) override {
    const float step = element_->GetAttribute<float>(DragWheelAttribute, 0.0F) *
                       element_->GetContext()->GetDensityIndependentPixelRatio();
    const float moved = offset - WheelDragRange / 2.0F;
    const float before = std::exchange(*offset_, offset) - WheelDragRange / 2.0F;
    const long turns = std::lround(moved / step) - std::lround(before / step);
    const Rml::Dictionary down{{"wheel_delta_y", Rml::Variant(turns > 0 ? 1.0F : -1.0F)}};
    for (long turn = 0; turn < std::abs(turns); ++turn) {
      element_->DispatchEvent(Rml::EventId::Mousescroll, down);
    }
  }

private:
  Rml::Element* element_;
  float* offset_;
};

bool dragsWheel(const Rml::Element& element) {
  return element.GetAttribute<float>(DragWheelAttribute, 0.0F) > 0.0F;
}

bool scrollsVertically(Rml::Element& element) {
  const auto overflow = element.GetComputedValues().overflow_y();
  return (overflow == Rml::Style::Overflow::Auto || overflow == Rml::Style::Overflow::Scroll) &&
         element.GetScrollHeight() > element.GetClientHeight();
}

Rml::Element* scrollableAt(Rml::Context& context, float x, float y) {
  for (Rml::Element* element = context.GetElementAtPoint(Rml::Vector2f{x, y}); element != nullptr;
       element = element->GetParentNode()) {
    if (dragsItself(element->GetTagName())) {
      return nullptr;
    }
    if (dragsWheel(*element) || scrollsVertically(*element)) {
      return element;
    }
  }
  return nullptr;
}

} // namespace

template <typename Use>
void RmlTouchScroll::withTarget(Rml::Element& element, Use&& use) {
  if (dragsWheel(element)) {
    WheelDragTarget target{element, wheelOffset_};
    std::forward<Use>(use)(target);
  } else {
    RmlScrollTarget target{element};
    std::forward<Use>(use)(target);
  }
}

void RmlTouchScroll::press(Rml::Context& context, float x, float y) {
  scroller_.stop();
  target_ = {};
  Rml::Element* element = scrollableAt(context, x, y);
  if (element == nullptr) {
    return;
  }
  target_ = element->GetObserverPtr();
  wheelOffset_ = WheelDragRange / 2.0F;
  withTarget(*element, [&](TouchScrollTarget& target) {
    scroller_.press(target, x, y, context.GetDensityIndependentPixelRatio(), time_->seconds());
  });
}

TouchDrag RmlTouchScroll::move(float x, float y) {
  if (!scroller_.pressed()) {
    return TouchDrag::None;
  }
  Rml::Element* element = target_.get();
  if (element == nullptr) {
    scroller_.stop();
    return TouchDrag::None;
  }
  TouchDrag drag = TouchDrag::None;
  withTarget(*element, [&](TouchScrollTarget& target) {
    drag = scroller_.move(target, x, y, time_->seconds());
  });
  return drag;
}

void RmlTouchScroll::release() {
  if (target_.get() == nullptr) {
    scroller_.stop();
    return;
  }
  scroller_.release(time_->seconds());
}

void RmlTouchScroll::tick(double seconds) {
  Rml::Element* element = target_.get();
  if (element == nullptr) {
    scroller_.stop();
    return;
  }
  withTarget(*element, [&](TouchScrollTarget& target) {
    scroller_.coast(target, static_cast<float>(seconds));
  });
}

void RmlTouchScroll::stopFling() {
  scroller_.stopFling();
}

void RmlTouchScroll::cancel() {
  scroller_.stop();
  target_ = {};
}

} // namespace dwe::ui
