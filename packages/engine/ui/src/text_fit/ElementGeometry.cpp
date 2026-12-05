#include "text_fit/ElementGeometry.hpp"

#include <RmlUi/Core/Box.h>
#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/FontEngineInterface.h>
#include <RmlUi/Core/FontMetrics.h>

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::ui::text_fit {
namespace {

bool drawsBorder(const Rml::ComputedValues& values) {
  return (values.border_top_width() > 0.0F && values.border_top_color().alpha > 0) ||
         (values.border_right_width() > 0.0F && values.border_right_color().alpha > 0) ||
         (values.border_bottom_width() > 0.0F && values.border_bottom_color().alpha > 0) ||
         (values.border_left_width() > 0.0F && values.border_left_color().alpha > 0);
}

// `tag#id.class` for one element, as the logs name it.
std::string nameOf(const Rml::Element& element) {
  std::string name = element.GetTagName();
  if (!element.GetId().empty()) {
    name += "#" + element.GetId();
  }
  std::string classes = element.GetClassNames();
  if (!classes.empty()) {
    std::ranges::replace(classes, ' ', '.');
    name += "." + classes;
  }
  return name;
}

// Characters that reach below the baseline; a line without them ends there.
bool reachesBelow(std::string_view line) {
  return line.find_first_of("gjpqy,;()[]{}|_@Q") != std::string_view::npos;
}

// Whether the player sees the text: it and every element round it are shown, and it is not
// transparent. Texts under a transform are left out: the layout's offsets leave transforms out.
bool seen(Rml::ElementText& text) {
  const Rml::ComputedValues& values = text.GetComputedValues();
  if (values.opacity() <= 0.0F || values.color().alpha == 0) {
    return false;
  }
  for (Rml::Element* element = &text; element != nullptr; element = element->GetParentNode()) {
    if (!element->IsVisible() || element->GetComputedValues().has_local_transform()) {
      return false;
    }
  }
  return true;
}

} // namespace

// How far `inner` passes `outer` on its worst side, in pixels (0 or less when it fits).
float overflowOf(const Rect& inner, const Rect& outer) {
  return std::max({outer.left - inner.left, outer.top - inner.top, inner.right - outer.right,
                   inner.bottom - outer.bottom});
}

bool drawsItself(const Rml::Element& element) {
  const Rml::ComputedValues& values = element.GetComputedValues();
  return values.has_decorator() || values.background_color().alpha > 0 || drawsBorder(values);
}

// Whether an element's frame is drawn by its empty children: two or more sprites side by side that
// cover it (a tab's left end, middle and right end).
bool framedByParts(Rml::Element& element) {
  int parts = 0;
  float covered = 0.0F;
  for (int i = 0; i < element.GetNumChildren(); ++i) {
    Rml::Element& child = *element.GetChild(i);
    if (child.GetNumChildren() == 0 && child.IsVisible() && drawsItself(child)) {
      ++parts;
      const Rml::Vector2f size = child.GetBox().GetSize(Rml::BoxArea::Border);
      covered += size.x * size.y;
    }
  }
  const Rml::Vector2f size = element.GetBox().GetSize(Rml::BoxArea::Border);
  return parts >= 2 && covered >= 0.9F * size.x * size.y;
}

// A box the player sees round a text: an element that draws a background, a border or a decorator
// (the original look's frames, its sprites), or one framed by parts.
bool drawsBox(Rml::Element& element) {
  return drawsItself(element) || framedByParts(element);
}

// A box that hides what is drawn under it.
bool opaque(const Rml::Element& element) {
  return element.GetComputedValues().background_color().alpha >= 0xF0;
}

bool clips(const Rml::Element& element) {
  const Rml::ComputedValues& values = element.GetComputedValues();
  return values.overflow_x() != Rml::Style::Overflow::Visible ||
         values.overflow_y() != Rml::Style::Overflow::Visible;
}

// An element whose content scrolls up and down (a list longer than its box).
bool scrollsVertically(const Rml::Element& element) {
  const Rml::Style::Overflow overflow = element.GetComputedValues().overflow_y();
  return overflow == Rml::Style::Overflow::Auto || overflow == Rml::Style::Overflow::Scroll;
}

// The area inside an element's border, where its content and padding go.
Rect paddingRect(Rml::Element& element) {
  const Rml::Vector2f offset = element.GetAbsoluteOffset(Rml::BoxArea::Padding);
  const Rml::Vector2f size = element.GetBox().GetSize(Rml::BoxArea::Padding);
  return {
      .left = offset.x, .top = offset.y, .right = offset.x + size.x, .bottom = offset.y + size.y};
}

// A box's inside: within its CSS border when it draws one, else its whole border box (a decorator
// draws its frame there, round the text).
Rect insideOf(Rml::Element& element) {
  if (drawsBorder(element.GetComputedValues())) {
    return paddingRect(element);
  }
  const Rml::Vector2f offset = element.GetAbsoluteOffset(Rml::BoxArea::Border);
  const Rml::Vector2f size = element.GetBox().GetSize(Rml::BoxArea::Border);
  return {
      .left = offset.x, .top = offset.y, .right = offset.x + size.x, .bottom = offset.y + size.y};
}

// An element and its parent up to the nearest one with an id: enough to find it in the RML.
std::string pathOf(const Rml::Element& element) {
  std::string path = nameOf(element);
  const Rml::Element* parent = element.GetParentNode();
  if (element.GetId().empty() && parent != nullptr && parent->GetParentNode() != nullptr) {
    path = pathOf(*parent) + " > " + path;
  }
  return path;
}

// How far two rectangles overlap: the smaller side of their intersection (0 or less if apart).
float overlapOf(const Rect& a, const Rect& b) {
  return std::min(std::min(a.right, b.right) - std::max(a.left, b.left),
                  std::min(a.bottom, b.bottom) - std::max(a.top, b.top));
}

Rect borderRect(Rml::Element& element) {
  const Rml::Vector2f offset = element.GetAbsoluteOffset(Rml::BoxArea::Border);
  const Rml::Vector2f size = element.GetBox().GetSize(Rml::BoxArea::Border);
  return {
      .left = offset.x, .top = offset.y, .right = offset.x + size.x, .bottom = offset.y + size.y};
}

bool isAncestor(const Rml::Element& ancestor, const Rml::Element* element) {
  for (; element != nullptr; element = element->GetParentNode()) {
    if (element == &ancestor) {
      return true;
    }
  }
  return false;
}

// The extent of a text's lines, and the lines joined with " / "; nothing for a blank text.
std::optional<SeenText> textOf(Rml::ElementText& text, float windowWidth, float windowHeight) {
  if (!seen(text) || text.GetLines().empty()) {
    return std::nullopt;
  }
  const Rml::FontMetrics& metrics =
      Rml::GetFontEngineInterface()->GetFontMetrics(text.GetFontFaceHandle());
  const Rml::Vector2f origin = text.GetAbsoluteOffset(Rml::BoxArea::Border);
  const float lineHeight = text.GetLineHeight();
  SeenText result{
      .owner = text.GetParentNode(),
      .extent = {.left = windowWidth, .top = windowHeight, .right = 0.0F, .bottom = 0.0F},
      .shown = {}};
  for (const Rml::ElementText::Line& line : text.GetLines()) {
    if (line.text.find_first_not_of(" \t\n") == std::string::npos) {
      continue;
    }
    // A line's position is where its baseline starts. Its height is the font's, within the line
    // box: a line height smaller than the font's ascent and descent cuts them (the modern font
    // leaves room above for accents), a larger one adds nothing the player sees.
    const float baseline = origin.y + line.position.y;
    const float leading = (lineHeight - (metrics.ascent + metrics.descent)) / 2.0F;
    const float lineTop = baseline - metrics.ascent - leading;
    Rect& extent = result.extent;
    extent.left = std::min(extent.left, origin.x + line.position.x);
    extent.right =
        std::max(extent.right, origin.x + line.position.x + static_cast<float>(line.width));
    extent.top = std::min(extent.top, std::max(baseline - metrics.ascent, lineTop));
    const float descent = reachesBelow(line.text) ? metrics.descent : 0.0F;
    extent.bottom = std::max(extent.bottom, std::min(baseline + descent, lineTop + lineHeight));
    result.shown += (result.shown.empty() ? "" : " / ") + line.text;
  }
  if (result.shown.empty() || result.owner == nullptr) {
    return std::nullopt;
  }
  return result;
}

} // namespace dwe::ui::text_fit
