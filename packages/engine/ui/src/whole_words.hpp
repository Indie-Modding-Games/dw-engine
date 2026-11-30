#pragma once

#include <RmlUi/Core/Element.h>

#include <vector>

namespace dwe::ui {

// Texts that break only between words (the minimap's name): while a word is wider than its box,
// its letters come up to 2dp closer and, if that is not enough, the text is drawn smaller with its
// own spacing. A bitmap face draws only whole steps of its size, so a size that did not narrow the
// line is shrunk again, down to the smallest one.
class WholeWords {
public:
  // Fits `element` from its skin's own size from now on (its text changed).
  void keep(Rml::Element& element);
  // Starts every text again from its skin's size (a new skin or font).
  void measureAgain();
  // One step for each shown text that does not fit yet; true when one changed and the layout has
  // to run again. `dpRatio` gives the pixels per dp.
  [[nodiscard]] bool fit(float dpRatio);

private:
  struct Text {
    Rml::ObserverPtr<Rml::Element> element;
    int tightenedDp = 0;
  };
  std::vector<Text> texts_;
};

} // namespace dwe::ui
