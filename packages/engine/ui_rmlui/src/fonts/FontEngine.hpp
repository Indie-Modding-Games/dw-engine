#pragma once

#include <BitmapFont.hpp>
#include <UiTextFont.hpp>

#include <RmlUi/Core/FontEngineInterface.h>

#include <optional>

#include "fonts/FallbackChains.hpp"
#include "fonts/FontCoverage.hpp"
#include "fonts/OriginalLookFaces.hpp"

namespace dwe::ui {

// RmlUi's font engine with the "original look" families over it. Every other family goes to
// RmlUi's own engine (FreeType), which this one wraps and forwards to, through the family's
// fallback chain when it has one.
class FontEngine final : public Rml::FontEngineInterface {
public:
  FontEngine(Rml::FontEngineInterface& freeType, OriginalLook look,
             std::optional<BitmapFont> bitmap,
             std::optional<BitmapFont> proportional = std::nullopt);

  [[nodiscard]] OriginalLookFaces& originalLook() { return originalLook_; }
  [[nodiscard]] FallbackChains& chains() { return chains_; }
  [[nodiscard]] const FaceCoverages& coverages() const { return coverages_; }

  void Initialize() override;
  void Shutdown() override;
  bool LoadFontFace(const Rml::String& fileName, int faceIndex, bool fallbackFace,
                    Rml::Style::FontWeight weight) override;
  bool LoadFontFace(const Rml::String& fileName, int faceIndex, const Rml::String& family,
                    Rml::Style::FontStyle style, Rml::Style::FontWeight weight,
                    bool fallbackFace) override;
  bool LoadFontFace(Rml::Span<const Rml::byte> data, int faceIndex, const Rml::String& family,
                    Rml::Style::FontStyle style, Rml::Style::FontWeight weight,
                    bool fallbackFace) override;
  Rml::FontFaceHandle GetFontFaceHandle(const Rml::String& family, Rml::Style::FontStyle style,
                                        Rml::Style::FontWeight weight, int size) override;
  Rml::FontEffectsHandle PrepareFontEffects(Rml::FontFaceHandle handle,
                                            const Rml::FontEffectList& fontEffects) override;
  const Rml::FontMetrics& GetFontMetrics(Rml::FontFaceHandle handle) override;
  int GetStringWidth(Rml::FontFaceHandle handle, Rml::StringView string,
                     const Rml::TextShapingContext& shaping,
                     Rml::Character priorCharacter) override;
  int GenerateString(Rml::RenderManager& renderManager, Rml::FontFaceHandle faceHandle,
                     Rml::FontEffectsHandle effectsHandle, Rml::StringView string,
                     Rml::Vector2f position, Rml::ColourbPremultiplied colour, float opacity,
                     const Rml::TextShapingContext& shaping,
                     Rml::TexturedMeshList& meshList) override;
  int GetVersion(Rml::FontFaceHandle handle) override;
  void ReleaseFontResources() override;

private:
  Rml::FontEngineInterface* freeType_;
  FaceCoverages coverages_;
  FallbackChains chains_;
  OriginalLookFaces originalLook_;
};

} // namespace dwe::ui
