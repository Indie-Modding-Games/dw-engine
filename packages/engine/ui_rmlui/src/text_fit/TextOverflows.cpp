#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/ElementText.h>

#include <algorithm>
#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "text_fit.hpp"
#include "text_fit/ElementGeometry.hpp"

namespace dwe::ui {
namespace {

using text_fit::borderRect;
using text_fit::clips;
using text_fit::drawsBox;
using text_fit::drawsItself;
using text_fit::framedByParts;
using text_fit::insideOf;
using text_fit::isAncestor;
using text_fit::opaque;
using text_fit::overflowOf;
using text_fit::overlapOf;
using text_fit::paddingRect;
using text_fit::pathOf;
using text_fit::Rect;
using text_fit::scrollsVertically;
using text_fit::SeenText;
using text_fit::textOf;

// The worst of what a text passes among the elements round it: the box drawn round it, what clips
// it, the window.
std::pair<float, std::string> worstContainer(const SeenText& text, Rml::ElementDocument& document,
                                             const Rect& window) {
  float worst = overflowOf(text.extent, window);
  std::string against = "off the window";
  bool boxFound = false;
  for (Rml::Element* element = text.owner; element != nullptr && element != &document;
       element = element->GetParentNode()) {
    const bool box = !boxFound && drawsBox(*element);
    boxFound = boxFound || box;
    if (!box && !clips(*element)) {
      continue;
    }
    const float past =
        overflowOf(text.extent, clips(*element) ? paddingRect(*element) : insideOf(*element));
    if (past > worst) {
      worst = past;
      against = "out of " + pathOf(*element);
    }
  }
  return {worst, against};
}

// The texts the player sees and the boxes drawn in a document, in document order: what comes later
// is drawn over what came before (z-index left aside).
struct DrawnOrder {
  std::vector<SeenText> texts;
  std::vector<Rml::Element*> boxes;
  std::unordered_map<const Rml::Element*, std::size_t> boxOrder;
};

DrawnOrder drawnOrderOf(Rml::ElementDocument& document, const Rect& window) {
  DrawnOrder drawn;
  std::size_t order = 0;
  const auto walk = [&](this const auto& self, Rml::Element& element) -> void {
    if (!element.IsVisible() || element.GetComputedValues().has_local_transform()) {
      return;
    }
    if (auto* text = rmlui_dynamic_cast<Rml::ElementText*>(&element)) {
      if (auto seenText = textOf(*text, window.right, window.bottom)) {
        seenText->order = order++;
        drawn.texts.push_back(std::move(*seenText));
      }
    } else if (drawsItself(element) && element.GetComputedValues().opacity() > 0.0F) {
      drawn.boxOrder.emplace(&element, order++);
      drawn.boxes.push_back(&element);
    }
    for (int i = 0; i < element.GetNumChildren(); ++i) {
      self(*element.GetChild(i));
    }
  };
  walk(document);
  return drawn;
}

// Checks each text of a laid out document against its boxes, the boxes beside it and the texts
// after it (findTextOverflows).
class OverflowCheck {
public:
  OverflowCheck(Rml::ElementDocument& document, std::string_view name, float dpRatio,
                const Rect& window)
      : document_{document}, name_{name}, dpRatio_{dpRatio}, tolerance_{3.0F * dpRatio},
        window_{window}, drawn_{drawnOrderOf(document, window)} {}

  std::vector<UiInspection::TextOverflow> run() {
    std::erase_if(drawn_.texts, [this](const SeenText& text) { return covered(text); });
    std::erase_if(drawn_.texts, [this](const SeenText& text) { return scrolledOut(text); });
    for (std::size_t i = 0; i < drawn_.texts.size(); ++i) {
      const SeenText& text = drawn_.texts[i];
      // Out of the box round it, past a clip or off the window.
      if (auto [worst, against] = worstContainer(text, document_, window_); worst > tolerance_) {
        report(text, std::move(against), worst);
        continue;
      }
      if (!crossesBox(text)) {
        overlapsText(i);
      }
    }
    return std::move(found_);
  }

private:
  // A text under an opaque box drawn after it (one window over another) is hidden, not out of
  // place.
  [[nodiscard]] bool covered(const SeenText& text) const {
    return std::ranges::any_of(drawn_.boxes, [&](Rml::Element* box) {
      return opaque(*box) && drawn_.boxOrder.at(box) > text.order &&
             !isAncestor(*box, text.owner) && overlapOf(text.extent, borderRect(*box)) > tolerance_;
    });
  }

  // A row a list has scrolled out of its box, wholly or in part, is not on screen: the player
  // scrolls to it, and it is checked then. Past the sides it is still out of place.
  [[nodiscard]] bool scrolledOut(const SeenText& text) const {
    for (Rml::Element* element = text.owner; element != nullptr && element != &document_;
         element = element->GetParentNode()) {
      if (!scrollsVertically(*element)) {
        continue;
      }
      const Rect inside = paddingRect(*element);
      if (inside.top - text.extent.top > tolerance_ ||
          text.extent.bottom - inside.bottom > tolerance_) {
        return true;
      }
    }
    return false;
  }

  // A box drawn before an opaque box round the text lies under it, out of the text's way.
  [[nodiscard]] bool underTextBox(const SeenText& text, Rml::Element& box) const {
    for (Rml::Element* element = text.owner; element != nullptr;
         element = element->GetParentNode()) {
      const auto found = drawn_.boxOrder.find(element);
      if (found != drawn_.boxOrder.end() && opaque(*element) &&
          found->second > drawn_.boxOrder.at(&box) && !isAncestor(*element, &box)) {
        return true;
      }
    }
    return false;
  }

  // The part of a box a list shows: what it has scrolled out of its box is not drawn, so a text
  // under the list (a description) does not cross it.
  [[nodiscard]] std::optional<Rect> shownPart(Rml::Element& box) const {
    Rect rect = borderRect(box);
    for (Rml::Element* element = box.GetParentNode(); element != nullptr && element != &document_;
         element = element->GetParentNode()) {
      if (scrollsVertically(*element)) {
        const Rect inside = paddingRect(*element);
        rect.top = std::max(rect.top, inside.top);
        rect.bottom = std::min(rect.bottom, inside.bottom);
      }
    }
    if (rect.bottom <= rect.top) {
      return std::nullopt;
    }
    return rect;
  }

  // Whether a box is beside the text, not round it: the box round the text, and the parts of a
  // frame round it, are checked with the text's containers.
  [[nodiscard]] bool besideText(const SeenText& text, Rml::Element& box) const {
    Rml::Element* parent = box.GetParentNode();
    return !isAncestor(box, text.owner) &&
           (parent == nullptr || !isAncestor(*parent, text.owner) || !framedByParts(*parent)) &&
           !underTextBox(text, box);
  }

  // Across the edge of a box drawn beside it (a label over its value's box).
  bool crossesBox(const SeenText& text) {
    for (Rml::Element* box : drawn_.boxes) {
      const std::optional<Rect> shown =
          besideText(text, *box) ? shownPart(*box) : std::optional<Rect>{};
      if (!shown) {
        continue;
      }
      const float overlap = overlapOf(text.extent, *shown);
      if (overlap > tolerance_ && overflowOf(text.extent, *shown) > tolerance_) {
        report(text, "across the edge of " + pathOf(*box), overlap);
        return true;
      }
    }
    return false;
  }

  // Over another text drawn after it.
  void overlapsText(std::size_t index) {
    const SeenText& text = drawn_.texts[index];
    for (std::size_t j = index + 1; j < drawn_.texts.size(); ++j) {
      const SeenText& other = drawn_.texts[j];
      const float overlap = overlapOf(text.extent, other.extent);
      if (overlap > tolerance_) {
        report(text, std::format("over the text '{}' ({})", other.shown, pathOf(*other.owner)),
               overlap);
        return;
      }
    }
  }

  void report(const SeenText& text, std::string against, float by) {
    found_.push_back({.document = std::string{name_},
                      .element = pathOf(*text.owner),
                      .text = text.shown,
                      .box = std::move(against),
                      .overflow = by / dpRatio_});
  }

  Rml::ElementDocument& document_;
  std::string_view name_;
  float dpRatio_;
  // One of the original's pixels: a font's cell has blank rows and columns round its glyphs.
  float tolerance_;
  Rect window_;
  DrawnOrder drawn_;
  std::vector<UiInspection::TextOverflow> found_;
};

} // namespace

std::vector<UiInspection::TextOverflow> findTextOverflows(Rml::ElementDocument& document,
                                                          std::string_view name, float dpRatio,
                                                          float windowWidth, float windowHeight) {
  if (!document.IsVisible()) {
    return {};
  }
  const Rect window{.left = 0.0F, .top = 0.0F, .right = windowWidth, .bottom = windowHeight};
  return OverflowCheck{document, name, dpRatio, window}.run();
}

} // namespace dwe::ui
