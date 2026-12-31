#pragma once

#include <UiHostTime.hpp>
#include <UiTouchFling.hpp>

#include <RmlUi/Core/Element.h>

namespace Rml {
class Context;
} // namespace Rml

namespace dwe::ui {

// A finger dragging an RmlUi list and its fling (docs/architecture/ui.md, «Touch drag
// scrolling»).
class RmlTouchScroll {
public:
  explicit RmlTouchScroll(const HostTime& time) : time_(&time) {}

  void press(Rml::Context& context, float x, float y);
  TouchDrag move(float x, float y);
  void release();
  void tick(double seconds);
  void stopFling();
  void cancel();

private:
  template <typename Use>
  void withTarget(Rml::Element& element, Use&& use);

  const HostTime* time_;
  TouchFling scroller_;
  Rml::ObserverPtr<Rml::Element> target_;
  float wheelOffset_ = 0.0F;
};

} // namespace dwe::ui
