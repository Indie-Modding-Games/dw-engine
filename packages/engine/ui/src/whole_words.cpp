#include "whole_words.hpp"

#include <RmlUi/Core/Box.h>
#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/ElementText.h>

#include <algorithm>
#include <cmath>
#include <format>

namespace dwe::ui {
namespace {

constexpr float MinimumFontDp = 6.0F;
// A little short of the box, so a word's last letter stays clear of its border.
constexpr float MarginDp = 3.0F;
constexpr int MostTightenedDp = 2;

// How wide the widest line of an element's own text is, in pixels (0 without text).
float widestTextLine(Rml::Element& element) {
  float widest = 0.0F;
  for (int child = 0; child < element.GetNumChildren(); ++child) {
    if (auto* text = rmlui_dynamic_cast<Rml::ElementText*>(element.GetChild(child))) {
      for (const Rml::ElementText::Line& line : text->GetLines()) {
        widest = std::max(widest, static_cast<float>(line.width));
      }
    }
  }
  return widest;
}

void fromSkinSize(Rml::Element& element) {
  element.RemoveProperty("font-size");
  element.RemoveProperty("letter-spacing");
}

} // namespace

void WholeWords::keep(Rml::Element& element) {
  std::erase_if(texts_, [&element](const Text& text) {
    return !text.element || text.element.get() == &element;
  });
  fromSkinSize(element);
  texts_.push_back({.element = element.GetObserverPtr()});
}

void WholeWords::measureAgain() {
  for (Text& text : texts_) {
    if (text.element) {
      fromSkinSize(*text.element.get());
      text.tightenedDp = 0;
    }
  }
}

bool WholeWords::fit(float dpRatio) {
  bool changed = false;
  for (Text& text : texts_) {
    if (!text.element || !text.element->IsVisible(true)) {
      continue;
    }
    Rml::Element& element = *text.element.get();
    const float widest = widestTextLine(element);
    const float room = element.GetBox().GetSize(Rml::BoxArea::Content).x;
    if (room <= 0.0F || widest <= room + 0.5F) {
      continue;
    }
    if (text.tightenedDp < MostTightenedDp) {
      ++text.tightenedDp;
      element.SetProperty("letter-spacing", std::format("{}dp", -text.tightenedDp));
      changed = true;
      continue;
    }
    const float size = element.GetComputedValues().font_size() / dpRatio;
    const float target = room - (MarginDp * dpRatio);
    const float fitted = std::max(MinimumFontDp, std::floor(size * target / widest * 4.0F) / 4.0F);
    if (fitted >= size) {
      continue;
    }
    element.RemoveProperty("letter-spacing");
    element.SetProperty("font-size", std::format("{:.2f}dp", fitted));
    changed = true;
  }
  return changed;
}

} // namespace dwe::ui
