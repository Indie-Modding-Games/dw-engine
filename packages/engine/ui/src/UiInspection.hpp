#pragma once

#include <UiBackendCalls.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::ui {

class InspectionCalls;

// The Ui's answers about the documents' elements: their focus, styles, texts, classes and where
// they are drawn, for the tests, the autotest routes and the notices that must stay clear of the
// windows.
class UiInspection {
public:
  // The id of the element that has the focus in a document, or an empty string.
  [[nodiscard]] std::string focusedElementId(std::string_view document) const;

  // The value of a style property of an element of a document (its body for an empty id) as RCSS
  // writes it, or an empty string when it has none, for tests.
  [[nodiscard]] std::string styleProperty(std::string_view document, std::string_view elementId,
                                          std::string_view property) const;

  // The text inside an element of a document, for tests.
  [[nodiscard]] std::string elementText(std::string_view document,
                                        std::string_view elementId) const;

  // Whether an element of a document has a class, as its scripts set it, for tests. An empty id
  // asks the document's body, which wears the skin's layout options.
  [[nodiscard]] bool elementHasClass(std::string_view document, std::string_view elementId,
                                     std::string_view className) const;

  // The centre of an element of a document in pixels, as drawn after the last update() (its RCSS
  // transforms and those of what holds it included, as they also move where the pointer hits it),
  // for tests and scripted runs that click on it; nullopt if there is no such element.
  struct Point {
    float x;
    float y;
  };
  [[nodiscard]] std::optional<Point> elementCenter(std::string_view document,
                                                   std::string_view elementId) const;
  // Whether an element of a document is shown: it and what holds it are not hidden. A hidden
  // element keeps the box it had, so its rectangle does not say.
  [[nodiscard]] bool elementShown(std::string_view document, std::string_view elementId) const;

  // A text the player sees that does not fit: it sticks out of the box drawn round it (the nearest
  // element with a background, a border or a decorator), is cut by an element that clips its
  // content, leaves the window, crosses the edge of a box beside it or lies over another text, by
  // more than one of the original's pixels (3dp). Texts under a later opaque box are hidden and
  // left out. For tests and routes (expect_text_fits).
  struct TextOverflow {
    std::string document;
    // The text's element, with its parents up to one with an id: "button#sleep > span.menu-label".
    std::string element;
    // The text as laid out, its lines joined with " / ".
    std::string text;
    // Where it goes, with the element as `element` names it: "out of div#panel", "across the edge
    // of div#value", "over the text 'Level' (span#level)" or "off the window".
    std::string box;
    // How far, in dp, on its worst side.
    float overflow = 0.0F;
  };
  // The texts of the shown documents that do not fit, as laid out by the last update().
  [[nodiscard]] std::vector<TextOverflow> overflowingTexts() const;

  // A rectangle in pixels, as laid out by the last update().
  struct Rect {
    float left = 0.0F;
    float top = 0.0F;
    float right = 0.0F;
    float bottom = 0.0F;

    friend bool operator==(const Rect&, const Rect&) = default;
  };
  // The border box of an element of a document; nullopt if there is no such element.
  [[nodiscard]] std::optional<Rect> elementRect(std::string_view document,
                                                std::string_view elementId) const;
  // Where an element's border box is drawn: elementRect moved and sized by the transforms of the
  // element and what holds it (a box drawn smaller to fit the window, a squeezed row). For the
  // pointer, which meets what is drawn.
  [[nodiscard]] std::optional<Rect> elementDrawnRect(std::string_view document,
                                                     std::string_view elementId) const;
  // What the player sees of the shown documents but one, within the window: each text's lines and
  // each box (an element with a background, a border or a decorator) and image, left out when it
  // or what holds it is hidden, transparent or under a transform (a box opening or closing). A
  // layer over most of the window (a scrim that dims the game) is not a box and is left out too.
  // For a notice that must stay clear of every window (the save indicator).
  [[nodiscard]] std::vector<Rect> drawnRects(std::string_view exceptDocument) const;
  // What the player sees of one shown document, the same way (nothing when it is hidden).
  [[nodiscard]] std::vector<Rect> drawnRectsIn(std::string_view document) const;
  // What the player sees of one element of a shown document and what it holds, the same way
  // (nothing when it, or what holds it, is hidden or there is no such element).
  [[nodiscard]] std::vector<Rect> drawnRectsOf(std::string_view document,
                                               std::string_view elementId) const;
  // What the player sees of every shown document but that element, what it holds and the boxes
  // round it (an element whose box holds it whole: its panel). For a part of a document that must
  // stay clear of the rest of it and of every window (the HUD's time in digits).
  [[nodiscard]] std::vector<Rect> drawnRectsAround(std::string_view document,
                                                   std::string_view elementId) const;

protected:
  explicit UiInspection(InspectionCalls& calls) : calls_{calls} {}

private:
  InspectionCalls& calls_;
};

// The calls UiInspection forwards to the backend (Backend::inspection).
class InspectionCalls : public BackendCalls {
public:
  [[nodiscard]] virtual std::string focusedElementId(std::string_view document) const = 0;
  [[nodiscard]] virtual std::string styleProperty(std::string_view document,
                                                  std::string_view elementId,
                                                  std::string_view property) const = 0;
  [[nodiscard]] virtual std::string elementText(std::string_view document,
                                                std::string_view elementId) const = 0;
  [[nodiscard]] virtual bool elementHasClass(std::string_view document, std::string_view elementId,
                                             std::string_view className) const = 0;
  [[nodiscard]] virtual std::optional<UiInspection::Point>
  elementCenter(std::string_view document, std::string_view elementId) const = 0;
  [[nodiscard]] virtual bool elementShown(std::string_view document,
                                          std::string_view elementId) const = 0;
  [[nodiscard]] virtual std::vector<UiInspection::TextOverflow> overflowingTexts() const = 0;
  [[nodiscard]] virtual std::optional<UiInspection::Rect>
  elementRect(std::string_view document, std::string_view elementId) const = 0;
  [[nodiscard]] virtual std::optional<UiInspection::Rect>
  elementDrawnRect(std::string_view document, std::string_view elementId) const = 0;
  [[nodiscard]] virtual std::vector<UiInspection::Rect>
  drawnRects(std::string_view exceptDocument) const = 0;
  [[nodiscard]] virtual std::vector<UiInspection::Rect>
  drawnRectsIn(std::string_view document) const = 0;
  [[nodiscard]] virtual std::vector<UiInspection::Rect>
  drawnRectsOf(std::string_view document, std::string_view elementId) const = 0;
  [[nodiscard]] virtual std::vector<UiInspection::Rect>
  drawnRectsAround(std::string_view document, std::string_view elementId) const = 0;
};

} // namespace dwe::ui
