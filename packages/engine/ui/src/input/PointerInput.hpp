#pragma once

#include <dwe/platform/events.hpp>
#include <dwe/ui/navigation.hpp>

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Element.h>

#include <array>
#include <vector>

#include "document/Documents.hpp"
#include "touch_scroll/rml_touch_scroll.hpp"

namespace dwe::ui {

// The mouse and the touch screen on the documents. While a menu is open the focus follows the
// pointer onto each entry it enters, so the highlighted entry is the one a click or confirm acts
// on. A pointer resting on an entry never takes the focus back from the keyboard or the gamepad,
// and neither does the position a window reports after a resize, which the player did not move.
// Each handler returns whether the UI takes the event.
class PointerInput {
public:
  bool moved(const platform::MouseMoved& moved, Rml::Context& context, Documents& documents);
  // A right click on an open menu backs out of it, as cancel does: it adds a step.
  bool buttonChanged(const platform::MouseButtonChanged& button, Rml::Context& context,
                     const Documents& documents, std::vector<NavCommand>& steps);
  bool wheel(const platform::MouseWheelMoved& wheel, Rml::Context& context,
             const Documents& documents);
  // The window lost the focus: buttons held now are released where the UI cannot see it. RmlUi
  // forgets them without a click, because the pointer leaves first.
  void focusLost(Rml::Context& context);
  // The pointer's position is not the player's (after a resize) until it moves again.
  void forget() { known_ = false; }
  void tick(double seconds) { touchScroll_.tick(seconds); }

private:
  void press(platform::MouseButton button, Rml::Context& context);
  void release(platform::MouseButton button, Rml::Context& context);
  // Whether an element is one the player picks: keyboard and gamepad navigation stops on it.
  static bool selectable(const Rml::Element* element);
  static Rml::Element* entryUnderPointer(Rml::Context& context);
  // Whether the open menu has a text field taking the keyboard's letters: the highlight stays on
  // it, where the letters go, until the field is left.
  static bool typingInTopModal(Documents& documents);

  RmlTouchScroll touchScroll_;
  float x_ = 0.0F;
  float y_ = 0.0F;
  // The entry under the pointer at its last move: the focus follows the pointer only onto another
  // entry.
  Rml::ObserverPtr<Rml::Element> entry_;
  std::array<bool, platform::MouseButtonCount> capturedButtons_{};
  // RmlUi's buttons (left, right, middle) held down, released on a focus loss.
  std::array<bool, 3> rmlButtonsDown_{};
  bool known_ = true;
};

} // namespace dwe::ui
