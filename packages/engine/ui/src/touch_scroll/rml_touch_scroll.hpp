#pragma once

#include <dwe/input/touch/scroll/drag_step.hpp>
#include <dwe/input/touch/scroll/fling_scroller.hpp>

#include <RmlUi/Core/Element.h>

#include "touch_scroll_constants.hpp"

namespace Rml {
class Context;
} // namespace Rml

namespace dwe::ui {

// A finger dragging an RmlUi list and its fling (apps/docs/architecture/ui.md, «Touch drag
// scrolling»).
class RmlTouchScroll {
public:
  void press(Rml::Context& context, float x, float y);
  input::touch::DragStep move(float x, float y);
  void release();
  void tick(double seconds);
  void stopFling();
  void cancel();

private:
  input::touch::FlingScroller scroller_{RmlFlingTuning};
  Rml::ObserverPtr<Rml::Element> target_;
};

} // namespace dwe::ui
