#include "fonts/FontEngine.hpp"

#include <RmlUi/Core/StringUtilities.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
#include <utility>

#include "fonts/BidiRuns.hpp"

namespace dwe::ui {
namespace {

Rml::TextShapingContext shapingOf(const Rml::TextShapingContext& line, const VisualRun& run) {
  return {.language = line.language,
          .text_direction =
              run.rightToLeft ? Rml::Style::Direction::Rtl : Rml::Style::Direction::Ltr,
          .font_kerning = line.font_kerning,
          .letter_spacing = line.letter_spacing};
}

// RmlUi's capitals leave accented letters small (UiTextFont.hpp: finishUppercase).
std::string capitalsOf(Rml::StringView given) {
  return finishUppercase({given.begin(), given.size()});
}

Rml::StringView viewOf(const std::string& text) {
  return {text.data(), text.data() + text.size()};
}

} // namespace

FontEngine::FontEngine(Rml::FontEngineInterface& freeType, OriginalLook look,
                       std::optional<BitmapFont> bitmap, std::optional<BitmapFont> proportional)
    : freeType_{&freeType}, chains_{freeType, coverages_},
      originalLook_{*this, std::move(look), std::move(bitmap), std::move(proportional)} {}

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
  const auto width = [&](Rml::StringView text, const Rml::TextShapingContext& runShaping,
                         Rml::Character prior) {
    if (const ChainFace* chain = chains_.face(handle)) {
      return chains_.stringWidth(*chain, text, runShaping, prior);
    }
    if (const BitmapFace* face = originalLook_.bitmaps().face(handle)) {
      return originalLook_.bitmaps().stringWidth(*face, text, runShaping, prior);
    }
    return freeType_->GetStringWidth(handle, text, runShaping, prior);
  };
  if (!needsBidi(string, shaping.text_direction)) {
    return width(string, shaping, priorCharacter);
  }
  int total = 0;
  for (const VisualRun& run : visualRuns(string, shaping.text_direction)) {
    total += width(run.text, shapingOf(shaping, run), priorCharacter);
    priorCharacter = Rml::Character::Null;
  }
  return total;
}

int FontEngine::GenerateString(Rml::RenderManager& renderManager, Rml::FontFaceHandle faceHandle,
                               Rml::FontEffectsHandle effectsHandle, Rml::StringView given,
                               Rml::Vector2f position, Rml::ColourbPremultiplied colour,
                               float opacity, const Rml::TextShapingContext& shaping,
                               Rml::TexturedMeshList& meshList) {
  const std::string capitals = capitalsOf(given);
  const Rml::StringView string = viewOf(capitals);
  const auto generate = [&](Rml::StringView text, Rml::Vector2f at,
                            const Rml::TextShapingContext& runShaping,
                            Rml::TexturedMeshList& meshes) {
    if (const ChainFace* chain = chains_.face(faceHandle)) {
      return chains_.generateString(renderManager, *chain, effectsHandle, text, at, colour, opacity,
                                    runShaping, meshes);
    }
    if (const BitmapFace* face = originalLook_.bitmaps().face(faceHandle)) {
      return originalLook_.bitmaps().generateString(renderManager, *face, effectsHandle, text, at,
                                                    colour, opacity, runShaping, meshes);
    }
    return freeType_->GenerateString(renderManager, faceHandle, effectsHandle, text, at, colour,
                                     opacity, runShaping, meshes);
  };
  if (!needsBidi(string, shaping.text_direction)) {
    return generate(string, position, shaping, meshList);
  }
  float penX = position.x;
  for (const VisualRun& run : visualRuns(string, shaping.text_direction)) {
    Rml::TexturedMeshList runMeshes;
    penX += static_cast<float>(
        generate(run.text, {penX, position.y}, shapingOf(shaping, run), runMeshes));
    std::ranges::move(runMeshes, std::back_inserter(meshList));
  }
  return static_cast<int>(std::lround(penX - position.x));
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
