#include "fonts/FontEngine.hpp"

#include <RmlUi/Core/StringUtilities.h>

#include <string>
#include <utility>

namespace dwe::ui {
namespace {

// RmlUi's capitals leave accented letters small (UiTextFont.hpp: finishUppercase).
std::string capitalsOf(Rml::StringView given) {
  return finishUppercase({given.begin(), given.size()});
}

Rml::StringView viewOf(const std::string& text) {
  return {text.data(), text.data() + text.size()};
}

} // namespace

FontEngine::FontEngine(Rml::FontEngineInterface& freeType, OriginalLook look,
                       std::optional<BitmapFont> bitmap)
    : freeType_{&freeType}, chains_{freeType, coverages_},
      originalLook_{*this, std::move(look), std::move(bitmap)} {}

void FontEngine::Initialize() {
  freeType_->Initialize();
}

void FontEngine::Shutdown() {
  originalLook_.bitmaps().release();
  freeType_->Shutdown();
}

bool FontEngine::LoadFontFace(const Rml::String& fileName, int faceIndex, bool fallbackFace,
                              Rml::Style::FontWeight weight) {
  if (!freeType_->LoadFontFace(fileName, faceIndex, fallbackFace, weight)) {
    return false;
  }
  coverages_.recordFile(fileName, faceIndex, {});
  return true;
}

bool FontEngine::LoadFontFace(const Rml::String& fileName, int faceIndex, const Rml::String& family,
                              Rml::Style::FontStyle style, Rml::Style::FontWeight weight,
                              bool fallbackFace) {
  if (!freeType_->LoadFontFace(fileName, faceIndex, family, style, weight, fallbackFace)) {
    return false;
  }
  coverages_.recordFile(fileName, faceIndex, family);
  return true;
}

bool FontEngine::LoadFontFace(Rml::Span<const Rml::byte> data, int faceIndex,
                              const Rml::String& family, Rml::Style::FontStyle style,
                              Rml::Style::FontWeight weight, bool fallbackFace) {
  if (!freeType_->LoadFontFace(data, faceIndex, family, style, weight, fallbackFace)) {
    return false;
  }
  coverages_.record(data, faceIndex, family);
  return true;
}

Rml::FontFaceHandle FontEngine::GetFontFaceHandle(const Rml::String& family,
                                                  Rml::Style::FontStyle style,
                                                  Rml::Style::FontWeight weight, int size) {
  if (originalLook_.claims(family)) {
    return originalLook_.faceHandle(family, style, weight, size);
  }
  if (const auto chained = chains_.faceHandle(family, style, weight, size)) {
    return *chained;
  }
  return freeType_->GetFontFaceHandle(family, style, weight, size);
}

Rml::FontEffectsHandle FontEngine::PrepareFontEffects(Rml::FontFaceHandle handle,
                                                      const Rml::FontEffectList& fontEffects) {
  // The effects (shadows, outlines) apply to what the modern face draws; the bitmap glyphs have
  // none.
  if (const BitmapFace* face = originalLook_.bitmaps().face(handle)) {
    return PrepareFontEffects(face->fallback, fontEffects);
  }
  if (ChainFace* chain = chains_.face(handle)) {
    return chains_.prepareEffects(*chain, fontEffects);
  }
  return freeType_->PrepareFontEffects(handle, fontEffects);
}

const Rml::FontMetrics& FontEngine::GetFontMetrics(Rml::FontFaceHandle handle) {
  if (const BitmapFace* face = originalLook_.bitmaps().face(handle)) {
    return face->metrics;
  }
  if (const ChainFace* chain = chains_.face(handle)) {
    return freeType_->GetFontMetrics(chain->primary);
  }
  return freeType_->GetFontMetrics(handle);
}

int FontEngine::GetStringWidth(Rml::FontFaceHandle handle, Rml::StringView given,
                               const Rml::TextShapingContext& shaping,
                               Rml::Character priorCharacter) {
  const std::string capitals = capitalsOf(given);
  const Rml::StringView string = viewOf(capitals);
  if (const ChainFace* chain = chains_.face(handle)) {
    return chains_.stringWidth(*chain, string, shaping, priorCharacter);
  }
  if (const BitmapFace* face = originalLook_.bitmaps().face(handle)) {
    return originalLook_.bitmaps().stringWidth(*face, string, shaping, priorCharacter);
  }
  return freeType_->GetStringWidth(handle, string, shaping, priorCharacter);
}

int FontEngine::GenerateString(Rml::RenderManager& renderManager, Rml::FontFaceHandle faceHandle,
                               Rml::FontEffectsHandle effectsHandle, Rml::StringView given,
                               Rml::Vector2f position, Rml::ColourbPremultiplied colour,
                               float opacity, const Rml::TextShapingContext& shaping,
                               Rml::TexturedMeshList& meshList) {
  const std::string capitals = capitalsOf(given);
  const Rml::StringView string = viewOf(capitals);
  if (const ChainFace* chain = chains_.face(faceHandle)) {
    return chains_.generateString(renderManager, *chain, effectsHandle, string, position, colour,
                                  opacity, shaping, meshList);
  }
  if (const BitmapFace* face = originalLook_.bitmaps().face(faceHandle)) {
    return originalLook_.bitmaps().generateString(renderManager, *face, effectsHandle, string,
                                                  position, colour, opacity, shaping, meshList);
  }
  return freeType_->GenerateString(renderManager, faceHandle, effectsHandle, string, position,
                                   colour, opacity, shaping, meshList);
}

int FontEngine::GetVersion(Rml::FontFaceHandle handle) {
  // The modern face adds glyphs to its textures as text asks for them; the bitmap atlas never
  // changes.
  if (const BitmapFace* face = originalLook_.bitmaps().face(handle)) {
    return GetVersion(face->fallback);
  }
  if (const ChainFace* chain = chains_.face(handle)) {
    return chains_.version(*chain);
  }
  return freeType_->GetVersion(handle);
}

void FontEngine::ReleaseFontResources() {
  originalLook_.bitmaps().release();
  chains_.release();
  freeType_->ReleaseFontResources();
}

} // namespace dwe::ui
