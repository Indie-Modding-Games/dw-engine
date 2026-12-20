#include "rml_touch_scroll.hpp"

#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Context.h>

#include <algorithm>
#include <chrono>
#include <string_view>

namespace dwe::ui {
namespace {

class RmlScrollTarget final : public input::touch::ScrollTarget {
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

double secondsNow() {
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool dragsItself(std::string_view tag) {
  return std::ranges::any_of(SelfDraggingTagPrefixes,
                             [&](std::string_view prefix) { return tag.starts_with(prefix); }) ||
         std::ranges::find(SelfDraggingTags, tag) != SelfDraggingTags.end();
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
    if (scrollsVertically(*element)) {
      return element;
    }
  }
  return nullptr;
}

input::touch::FlingTuning tuningFor(const Rml::Context& context) {
  input::touch::FlingTuning tuning = RmlFlingTuning;
  tuning.dragThreshold *= context.GetDensityIndependentPixelRatio();
  return tuning;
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
  scroller_ = input::touch::FlingScroller{tuningFor(context)};
  scroller_.press(RmlScrollTarget{*element}, {.along = y, .across = x}, secondsNow());
}

input::touch::DragStep RmlTouchScroll::move(float x, float y) {
  if (!scroller_.pressed()) {
    return input::touch::DragStep::None;
  }
  Rml::Element* element = target_.get();
  if (element == nullptr) {
    scroller_.stop();
    return input::touch::DragStep::None;
  }
  RmlScrollTarget target{*element};
  return scroller_.move(target, {.along = y, .across = x}, secondsNow());
}

void RmlTouchScroll::release() {
  if (target_.get() == nullptr) {
    scroller_.stop();
    return;
  }
  scroller_.release(secondsNow());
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
