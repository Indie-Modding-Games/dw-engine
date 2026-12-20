#include <UiInspection.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::ui {

std::string UiInspection::focusedElementId(std::string_view document) const {
  return calls_.focusedElementId(document);
}

std::string UiInspection::styleProperty(std::string_view document, std::string_view elementId,
                                        std::string_view property) const {
  return calls_.styleProperty(document, elementId, property);
}

std::string UiInspection::elementText(std::string_view document, std::string_view elementId) const {
  return calls_.elementText(document, elementId);
}

bool UiInspection::elementHasClass(std::string_view document, std::string_view elementId,
                                   std::string_view className) const {
  return calls_.elementHasClass(document, elementId, className);
}

std::optional<UiInspection::Point> UiInspection::elementCenter(std::string_view document,
                                                               std::string_view elementId) const {
  return calls_.elementCenter(document, elementId);
}

bool UiInspection::elementShown(std::string_view document, std::string_view elementId) const {
  return calls_.elementShown(document, elementId);
}

std::vector<UiInspection::TextOverflow> UiInspection::overflowingTexts() const {
  return calls_.overflowingTexts();
}

std::optional<UiInspection::Rect> UiInspection::elementRect(std::string_view document,
                                                            std::string_view elementId) const {
  return calls_.elementRect(document, elementId);
}

std::optional<UiInspection::Rect> UiInspection::elementDrawnRect(std::string_view document,
                                                                 std::string_view elementId) const {
  return calls_.elementDrawnRect(document, elementId);
}

std::vector<UiInspection::Rect> UiInspection::drawnRects(std::string_view exceptDocument) const {
  return calls_.drawnRects(exceptDocument);
}

std::vector<UiInspection::Rect> UiInspection::drawnRectsIn(std::string_view document) const {
  return calls_.drawnRectsIn(document);
}

std::vector<UiInspection::Rect> UiInspection::drawnRectsOf(std::string_view document,
                                                           std::string_view elementId) const {
  return calls_.drawnRectsOf(document, elementId);
}

std::vector<UiInspection::Rect> UiInspection::drawnRectsAround(std::string_view document,
                                                               std::string_view elementId) const {
  return calls_.drawnRectsAround(document, elementId);
}

} // namespace dwe::ui
