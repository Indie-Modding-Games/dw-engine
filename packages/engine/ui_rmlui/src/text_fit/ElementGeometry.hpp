#pragma once

#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementText.h>

#include <cstddef>
#include <optional>
#include <string>

// How the texts and boxes of a laid out document lie, for the text fit checks (text_fit.hpp).
namespace dwe::ui::text_fit {

// A rectangle in pixels.
struct Rect {
  float left = 0.0F;
  float top = 0.0F;
  float right = 0.0F;
  float bottom = 0.0F;
};

// How far `inner` passes `outer` on its worst side, in pixels (0 or less when it fits).
[[nodiscard]] float overflowOf(const Rect& inner, const Rect& outer);

[[nodiscard]] bool drawsItself(const Rml::Element& element);

// Whether an element's frame is drawn by its empty children: two or more sprites side by side that
// cover it (a tab's left end, middle and right end).
[[nodiscard]] bool framedByParts(Rml::Element& element);

// A box the player sees round a text: an element that draws a background, a border or a decorator
// (the original look's frames, its sprites), or one framed by parts.
[[nodiscard]] bool drawsBox(Rml::Element& element);

// A box that hides what is drawn under it.
[[nodiscard]] bool opaque(const Rml::Element& element);

[[nodiscard]] bool clips(const Rml::Element& element);

// An element whose content scrolls up and down (a list longer than its box).
[[nodiscard]] bool scrollsVertically(const Rml::Element& element);

// The area inside an element's border, where its content and padding go.
[[nodiscard]] Rect paddingRect(Rml::Element& element);

// A box's inside: within its CSS border when it draws one, else its whole border box (a decorator
// draws its frame there, round the text).
[[nodiscard]] Rect insideOf(Rml::Element& element);

// An element and its parent up to the nearest one with an id: enough to find it in the RML.
[[nodiscard]] std::string pathOf(const Rml::Element& element);

// How far two rectangles overlap: the smaller side of their intersection (0 or less if apart).
[[nodiscard]] float overlapOf(const Rect& a, const Rect& b);

[[nodiscard]] Rect borderRect(Rml::Element& element);

[[nodiscard]] bool isAncestor(const Rml::Element& ancestor, const Rml::Element* element);

// A text the player sees: its lines' extent and its element.
struct SeenText {
  Rml::Element* owner = nullptr;
  Rect extent;
  std::string shown;
  // Where it is drawn among the document's texts and boxes, in document order.
  std::size_t order = 0;
};

// The extent of a text's lines, and the lines joined with " / "; nothing for a blank text.
[[nodiscard]] std::optional<SeenText> textOf(Rml::ElementText& text, float windowWidth,
                                             float windowHeight);

} // namespace dwe::ui::text_fit
