#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementText.h>

#include <algorithm>
#include <optional>
#include <vector>

#include "text_fit.hpp"
#include "text_fit/ElementGeometry.hpp"

namespace dwe::ui {

using text_fit::borderRect;
using text_fit::drawsItself;
using text_fit::isAncestor;
using text_fit::Rect;
using text_fit::textOf;

std::vector<UiInspection::Rect> findDrawnRects(Rml::Element& root, float windowWidth,
                                               float windowHeight, Rml::Element* leftOut) {
  std::vector<UiInspection::Rect> found;
  if (!root.IsVisible(true)) {
    return found;
  }
  const std::optional<Rect> leftOutRect =
      leftOut != nullptr ? std::optional{borderRect(*leftOut)} : std::nullopt;
  // A box round the element left out (its panel) holds it; one beside it does not.
  const auto holdsLeftOut = [&](Rml::Element& element) {
    if (!leftOutRect || !isAncestor(element, leftOut)) {
      return false;
    }
    const Rect rect = borderRect(element);
    return rect.left <= leftOutRect->left && rect.top <= leftOutRect->top &&
           leftOutRect->right <= rect.right && leftOutRect->bottom <= rect.bottom;
  };
  const Rect window{.left = 0.0F, .top = 0.0F, .right = windowWidth, .bottom = windowHeight};
  // A layer over half the window or more dims the game (a scrim); it is not a window.
  const float layerArea = 0.5F * windowWidth * windowHeight;
  const auto add = [&](const Rect& rect) {
    const Rect inside{.left = std::max(rect.left, window.left),
                      .top = std::max(rect.top, window.top),
                      .right = std::min(rect.right, window.right),
                      .bottom = std::min(rect.bottom, window.bottom)};
    const float width = inside.right - inside.left;
    const float height = inside.bottom - inside.top;
    if (width <= 0.0F || height <= 0.0F || width * height >= layerArea) {
      return;
    }
    found.push_back(
        {.left = inside.left, .top = inside.top, .right = inside.right, .bottom = inside.bottom});
  };
  const auto walk = [&](this const auto& self, Rml::Element& element) -> void {
    if (&element == leftOut || !element.IsVisible() ||
        element.GetComputedValues().has_local_transform() ||
        element.GetComputedValues().opacity() <= 0.0F) {
      return;
    }
    if (auto* text = rmlui_dynamic_cast<Rml::ElementText*>(&element)) {
      if (auto seenText = textOf(*text, windowWidth, windowHeight)) {
        add(seenText->extent);
      }
    } else if ((drawsItself(element) || element.GetTagName() == "img") && !holdsLeftOut(element)) {
      add(borderRect(element));
    }
    for (int i = 0; i < element.GetNumChildren(); ++i) {
      self(*element.GetChild(i));
    }
  };
  walk(root);
  return found;
}

} // namespace dwe::ui
