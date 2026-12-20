#pragma once

#include <UiTextFont.hpp>

#include <RmlUi/Core/FontEngineInterface.h>

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "fonts/FontCoverage.hpp"

namespace dwe::ui {

// A chained family at one size: its own face and the faces of its chain that draw what it lacks,
// in the order the player's language tries them.
struct ChainFace {
  Rml::String family;
  Rml::Style::FontStyle style;
  Rml::Style::FontWeight weight;
  int size = 0;
  Rml::FontFaceHandle primary = 0;
  const FontCoverage* primaryCoverage = nullptr;
  std::vector<Rml::FontFaceHandle> fallbacks;
  std::vector<const FontCoverage*> coverages;
  std::map<Rml::FontEffectsHandle, std::vector<Rml::FontEffectsHandle>> effects;
};

// The families with a fallback chain (ui/fonts/fallbacks.yaml): each character a family lacks
// draws with the first face of its chain that has it, so no text of any script draws as empty
// boxes. The faces themselves are FreeType's.
class FallbackChains {
public:
  FallbackChains(Rml::FontEngineInterface& freeType, const FaceCoverages& coverages);

  void set(std::vector<FallbackChain> chains);
  // True when the faces the language draws with changed.
  bool setLanguage(std::string_view language);
  // Nothing when the family has no chain.
  [[nodiscard]] std::optional<Rml::FontFaceHandle> faceHandle(const Rml::String& family,
                                                              Rml::Style::FontStyle style,
                                                              Rml::Style::FontWeight weight,
                                                              int size);
  [[nodiscard]] ChainFace* face(Rml::FontFaceHandle handle) const;
  Rml::FontEffectsHandle prepareEffects(ChainFace& face, const Rml::FontEffectList& fontEffects);
  [[nodiscard]] int stringWidth(const ChainFace& face, Rml::StringView string,
                                const Rml::TextShapingContext& shaping,
                                Rml::Character priorCharacter);
  int generateString(Rml::RenderManager& renderManager, const ChainFace& face,
                     Rml::FontEffectsHandle effectsHandle, Rml::StringView string,
                     Rml::Vector2f position, Rml::ColourbPremultiplied colour, float opacity,
                     const Rml::TextShapingContext& shaping, Rml::TexturedMeshList& meshList);
  [[nodiscard]] int version(const ChainFace& face);
  void release() { faces_.clear(); }

private:
  [[nodiscard]] const FallbackChain* chainOf(const Rml::String& family) const;
  [[nodiscard]] std::unique_ptr<ChainFace>
  makeFace(const FallbackChain& chain, Rml::FontFaceHandle primary, const Rml::String& family,
           Rml::Style::FontStyle style, Rml::Style::FontWeight weight, int size);

  Rml::FontEngineInterface* freeType_;
  const FaceCoverages* coverages_;
  std::vector<FallbackChain> chains_;
  std::string language_;
  std::vector<std::unique_ptr<ChainFace>> faces_;
};

} // namespace dwe::ui
