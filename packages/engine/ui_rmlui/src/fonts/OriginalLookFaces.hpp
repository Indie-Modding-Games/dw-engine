#pragma once

#include <BitmapFont.hpp>
#include <UiTextFont.hpp>

#include <RmlUi/Core/FontEngineInterface.h>

#include <optional>

#include "fonts/BitmapFaces.hpp"

namespace dwe::ui {

// The "original look" families (ui/fonts/original_look.yaml). They draw with the bitmap font or
// with the modern family, as the player's choice says. The dialogue family is the same font as the
// script's textboxes draw it: a space advances as far as the glyph before it.
class OriginalLookFaces {
public:
  // Without a bitmap font, the original choice draws with the modern family too.
  OriginalLookFaces(Rml::FontEngineInterface& engine, OriginalLook look,
                    std::optional<BitmapFont> bitmap,
                    std::optional<BitmapFont> proportional = std::nullopt);

  // Changes what the families draw with. Documents only see it once RmlUi releases its font
  // resources.
  void setTextFont(TextFont font) {
    textFont_ = font;
    bitmaps_.useClassic(font == TextFont::Classic);
  }
  [[nodiscard]] TextFont textFont() const { return textFont_; }
  [[nodiscard]] BitmapFaces& bitmaps() { return bitmaps_; }
  [[nodiscard]] bool claims(const Rml::String& family) const;
  // The bitmap face, or the modern family's face through the engine.
  Rml::FontFaceHandle faceHandle(const Rml::String& family, Rml::Style::FontStyle style,
                                 Rml::Style::FontWeight weight, int size);

private:
  Rml::FontEngineInterface* engine_;
  OriginalLook look_;
  TextFont textFont_;
  BitmapFaces bitmaps_;
};

} // namespace dwe::ui
