#include "rml_touch_scroll.hpp"

#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Context.h>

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
    if (scrollsVertically(*element)) {
      return element;
    }
  }
  return nullptr;
}

} // namespace

void RmlTouchScroll::press(Rml::Context& context, float x, float y) {
  scroller_.stop();
  target_ = {};
  Rml::Element* element = scrollableAt(context, x, y);
  if (element == nullptr) {
    return;
  }
  target_ = element->GetObserverPtr();
  RmlScrollTarget target{*element};
  scroller_.press(target, x, y, context.GetDensityIndependentPixelRatio(), time_->seconds());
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
  RmlScrollTarget target{*element};
  return scroller_.move(target, x, y, time_->seconds());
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
  RmlScrollTarget target{*element};
  scroller_.coast(target, static_cast<float>(seconds));
}

void RmlTouchScroll::stopFling() {
  scroller_.stopFling();
}

void RmlTouchScroll::cancel() {
  scroller_.stop();
  target_ = {};
}

} // namespace dwe::ui
