// The Ui's questions about the documents' elements: where they are, what they show and how they are
// styled, for the tests, the autotest routes and the app's touch and text input.

#include <Ui.hpp>

#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/ElementUtilities.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include "UiCore.hpp"
#include "text_fit.hpp"
#include "ui_selectors.hpp"

namespace dwe::ui {
namespace {

// The element of a screen's document with this id; the document itself for an empty id when
// `wholeDocument`.
Rml::Element* elementOf(const UiCore& ui, std::string_view document, std::string_view elementId,
                        bool wholeDocument = false) {
  const Document* found = ui.documents.findScreen(document);
  if (found == nullptr) {
    return nullptr;
  }
  if (wholeDocument && elementId.empty()) {
    return found->element;
  }
  return found->element->GetElementById(std::string{elementId});
}

// Where an element's border box is laid out, before any transform.
struct BorderBox {
  Rml::Vector2f offset;
  Rml::Vector2f size;
};

BorderBox borderBoxOf(Rml::Element& element) {
  return {.offset = element.GetAbsoluteOffset(Rml::BoxArea::Border),
          .size = element.GetBox().GetSize(Rml::BoxArea::Border)};
}

std::optional<BorderBox> borderBoxOf(const UiCore& ui, std::string_view document,
                                     std::string_view elementId) {
  Rml::Element* element = elementOf(ui, document, elementId);
  if (element == nullptr) {
    return std::nullopt;
  }
  return borderBoxOf(*element);
}

std::vector<UiInspection::Rect> drawnRectsUnder(const UiCore& ui, Rml::Element& root,
                                                Rml::Element* except = nullptr) {
  const Rml::Vector2i size = ui.rml.context->GetDimensions();
  return findDrawnRects(root, static_cast<float>(size.x), static_cast<float>(size.y), except);
}

} // namespace

std::vector<std::string> UiFrame::promptActions() const {
  const Document* modal = core_.documents.modalStack.empty()
                              ? nullptr
                              : core_.documents.find(core_.documents.modalStack.back());
  std::vector<std::string> actions;
  if (modal == nullptr || !modal->element->IsVisible()) {
    return actions;
  }
  Rml::ElementList found;
  modal->element->QuerySelectorAll(found, "[" + Rml::String{PromptActionAttribute} + "]");
  for (Rml::Element* element : found) {
    if (!element->IsVisible(true)) {
      continue;
    }
    auto action = element->GetAttribute<Rml::String>(Rml::String{PromptActionAttribute}, "");
    if (!action.empty() && std::ranges::find(actions, action) == actions.end()) {
      actions.push_back(std::move(action));
    }
  }
  return actions;
}

std::optional<UiFrame::Area> UiFrame::editingField() const {
  Rml::ElementList found;
  core_.rml.context->GetRootElement()->QuerySelectorAll(found, Rml::String{EditingFieldSelector});
  for (Rml::Element* element : found) {
    if (!element->IsVisible(true)) {
      continue;
    }
    const auto [origin, size] = borderBoxOf(*element);
    return Area{.x = static_cast<int>(origin.x),
                .y = static_cast<int>(origin.y),
                .width = static_cast<int>(size.x),
                .height = static_cast<int>(size.y)};
  }
  return std::nullopt;
}

std::string UiInspection::focusedElementId(std::string_view document) const {
  const Document* found = core_.documents.findScreen(document);
  Rml::Element* focus = core_.rml.context->GetFocusElement();
  if (found == nullptr || focus == nullptr || focus->GetOwnerDocument() != found->element) {
    return {};
  }
  return focus->GetId();
}

std::string UiInspection::styleProperty(std::string_view document, std::string_view elementId,
                                        std::string_view property) const {
  Rml::Element* element = elementOf(core_, document, elementId, true);
  const Rml::Property* value =
      element != nullptr ? element->GetProperty(std::string{property}) : nullptr;
  return value != nullptr ? value->ToString() : std::string{};
}

std::string UiInspection::elementText(std::string_view document, std::string_view elementId) const {
  Rml::Element* element = elementOf(core_, document, elementId);
  return element != nullptr ? element->GetInnerRML() : std::string{};
}

bool UiInspection::elementHasClass(std::string_view document, std::string_view elementId,
                                   std::string_view className) const {
  Rml::Element* element = elementOf(core_, document, elementId, true);
  return element != nullptr && element->IsClassSet(std::string{className});
}

std::optional<UiInspection::Point> UiInspection::elementCenter(std::string_view document,
                                                               std::string_view elementId) const {
  Rml::Element* element = elementOf(core_, document, elementId);
  if (element == nullptr) {
    return std::nullopt;
  }
  const auto [offset, size] = borderBoxOf(*element);
  const Rml::Vector2f laidOut = offset + (size / 2.0F);
  // Where the centre is drawn: RCSS transforms of the element and what holds it move it, and the
  // pointer hits it there. Element::Project takes a window point back to the laid out plane; near
  // the centre that is an affine map, so one step of its inverse finds the drawn centre.
  constexpr float Step = 16.0F;
  Rml::Vector2f here = laidOut;
  Rml::Vector2f right = laidOut + Rml::Vector2f{Step, 0.0F};
  Rml::Vector2f down = laidOut + Rml::Vector2f{0.0F, Step};
  if (!element->Project(here) || !element->Project(right) || !element->Project(down)) {
    return Point{.x = laidOut.x, .y = laidOut.y};
  }
  const Rml::Vector2f column0 = (right - here) / Step;
  const Rml::Vector2f column1 = (down - here) / Step;
  const float determinant = (column0.x * column1.y) - (column1.x * column0.y);
  if (std::abs(determinant) < 1e-6F) {
    return Point{.x = laidOut.x, .y = laidOut.y};
  }
  const Rml::Vector2f miss = laidOut - here;
  const Rml::Vector2f shift{((column1.y * miss.x) - (column1.x * miss.y)) / determinant,
                            ((column0.x * miss.y) - (column0.y * miss.x)) / determinant};
  return Point{.x = laidOut.x + shift.x, .y = laidOut.y + shift.y};
}

bool UiInspection::elementShown(std::string_view document, std::string_view elementId) const {
  const Rml::Element* element = elementOf(core_, document, elementId);
  return element != nullptr && element->IsVisible(true);
}

std::vector<UiInspection::TextOverflow> UiInspection::overflowingTexts() const {
  std::vector<TextOverflow> found;
  const Rml::Vector2i size = core_.rml.context->GetDimensions();
  const float dpRatio = core_.rml.context->GetDensityIndependentPixelRatio();
  for (const auto& [name, document] : core_.documents.entries) {
    auto overflows = findTextOverflows(*document.element, name, dpRatio, static_cast<float>(size.x),
                                       static_cast<float>(size.y));
    found.insert(found.end(), std::make_move_iterator(overflows.begin()),
                 std::make_move_iterator(overflows.end()));
  }
  return found;
}

std::optional<UiInspection::Rect> UiInspection::elementRect(std::string_view document,
                                                            std::string_view elementId) const {
  const std::optional<BorderBox> box = borderBoxOf(core_, document, elementId);
  if (!box) {
    return std::nullopt;
  }
  const auto [offset, size] = *box;
  return Rect{
      .left = offset.x, .top = offset.y, .right = offset.x + size.x, .bottom = offset.y + size.y};
}

std::optional<UiInspection::Rect> UiInspection::elementDrawnRect(std::string_view document,
                                                                 std::string_view elementId) const {
  Rml::Element* element = elementOf(core_, document, elementId);
  if (element == nullptr) {
    return std::nullopt;
  }
  Rml::Rectanglef drawn;
  if (!Rml::ElementUtilities::GetBoundingBox(drawn, element, Rml::BoxArea::Border)) {
    return elementRect(document, elementId);
  }
  return Rect{
      .left = drawn.Left(), .top = drawn.Top(), .right = drawn.Right(), .bottom = drawn.Bottom()};
}

std::vector<UiInspection::Rect> UiInspection::drawnRects(std::string_view exceptDocument) const {
  std::vector<Rect> found;
  for (const auto& [name, document] : core_.documents.entries) {
    if (name == exceptDocument) {
      continue;
    }
    auto rects = drawnRectsUnder(core_, *document.element);
    found.insert(found.end(), rects.begin(), rects.end());
  }
  return found;
}

std::vector<UiInspection::Rect> UiInspection::drawnRectsIn(std::string_view document) const {
  const Document* found = core_.documents.findScreen(document);
  if (found == nullptr) {
    return {};
  }
  return drawnRectsUnder(core_, *found->element);
}

std::vector<UiInspection::Rect> UiInspection::drawnRectsOf(std::string_view document,
                                                           std::string_view elementId) const {
  Rml::Element* element = elementOf(core_, document, elementId);
  if (element == nullptr) {
    return {};
  }
  return drawnRectsUnder(core_, *element);
}

std::vector<UiInspection::Rect> UiInspection::drawnRectsAround(std::string_view document,
                                                               std::string_view elementId) const {
  Rml::Element* element = elementOf(core_, document, elementId);
  std::vector<Rect> found;
  for (const auto& [name, shown] : core_.documents.entries) {
    auto rects = drawnRectsUnder(core_, *shown.element, name == document ? element : nullptr);
    found.insert(found.end(), rects.begin(), rects.end());
  }
  return found;
}

} // namespace dwe::ui
