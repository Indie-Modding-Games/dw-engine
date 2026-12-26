#pragma once

#include <array>

namespace Rml {
class Element;
class ElementDocument;
} // namespace Rml

namespace dwe::ui {

class UiSettings;

// The insets of a window in pixels: left, top, right, bottom.
using SafeAreaInsets = std::array<float, 4>;

// What a document's pieces were last moved in for.
struct SafeAreaPlacement {
  SafeAreaInsets insets{};
  const void* sheet = nullptr;
  float scale = 0.0F;

  bool operator==(const SafeAreaPlacement&) const = default;
};

// The insets the game publishes (safe_area.*).
[[nodiscard]] SafeAreaInsets safeAreaOf(const UiSettings& settings);

// Those of the sides the document keeps its pieces off: the ones its body names
// (safe-area="left right"), or, when it names none, all for a HUD or a notice and none for a menu.
[[nodiscard]] SafeAreaInsets insetsFor(const Rml::ElementDocument& document, bool modal,
                                       const SafeAreaInsets& insets);

// Moves a document's corner pieces out of the screen's cut-outs (apps/docs/architecture/ui.md, «The
// safe area»): each piece its style sheet anchors to a side by a length gets that side's inset on
// top of its margin. Pieces past the middle, or placed by a percentage or by a script, follow the
// picture and stay. It reads the styles, so it goes after the context's update; true when that
// update must run again.
[[nodiscard]] bool keepInSafeArea(Rml::ElementDocument& document, const SafeAreaInsets& insets,
                                  SafeAreaPlacement& placed);

} // namespace dwe::ui
