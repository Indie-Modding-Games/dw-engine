#include "fonts/OriginalLookFaces.hpp"

#include <RmlUi/Core/StringUtilities.h>

#include <utility>

namespace dwe::ui {
namespace {

// RmlUi hands families to the engine in lowercase, as RCSS compares them, and its own engine
// expects them so.
OriginalLook lowercaseFamilies(OriginalLook look) {
  look.family = Rml::StringUtilities::ToLower(look.family);
  look.modernFamily = Rml::StringUtilities::ToLower(look.modernFamily);
  look.dialogueFamily = Rml::StringUtilities::ToLower(look.dialogueFamily);
  look.fallbackFamily = Rml::StringUtilities::ToLower(look.fallbackFamily);
  look.condensedFamily = Rml::StringUtilities::ToLower(look.condensedFamily);
  return look;
}

} // namespace

OriginalLookFaces::OriginalLookFaces(Rml::FontEngineInterface& engine, OriginalLook look,
                                     std::optional<BitmapFont> bitmap,
                                     std::optional<BitmapFont> proportional)
    : engine_{&engine}, look_{lowercaseFamilies(std::move(look))}, textFont_{look_.defaultFont},
      bitmaps_{engine, look_, std::move(bitmap), std::move(proportional)} {
  bitmaps_.useClassic(textFont_ == TextFont::Classic);
}

bool OriginalLookFaces::claims(const Rml::String& family) const {
  return family == look_.family ||
         (!look_.dialogueFamily.empty() && family == look_.dialogueFamily) ||
         (!look_.condensedFamily.empty() && family == look_.condensedFamily);
}

Rml::FontFaceHandle OriginalLookFaces::faceHandle(const Rml::String& family,
                                                  Rml::Style::FontStyle style,
                                                  Rml::Style::FontWeight weight, int size) {
  if (textFont_ != TextFont::Modern && bitmaps_.available()) {
    return bitmaps_.faceHandle(family == look_.dialogueFamily,
                               !look_.condensedFamily.empty() && family == look_.condensedFamily,
                               style, weight, size);
  }
  return engine_->GetFontFaceHandle(look_.modernFamily, style, weight, size);
}

} // namespace dwe::ui
