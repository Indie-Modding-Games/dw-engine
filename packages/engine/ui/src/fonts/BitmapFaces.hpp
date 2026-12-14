#pragma once

#include <BitmapFont.hpp>
#include <UiTextFont.hpp>

#include <RmlUi/Core/CallbackTexture.h>
#include <RmlUi/Core/FontEngineInterface.h>
#include <RmlUi/Core/FontMetrics.h>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace dwe::ui {

// The bitmap font at one size: drawn `scale` times larger, with the modern face that draws what
// it lacks.
struct BitmapFace {
  const BitmapFont* font = nullptr;
  // The dialogue family's: a space takes the advance of the glyph before it.
  bool dialogue = false;
  // The condensed family's: the font's narrower lowercase, for names too wide for their field.
  bool condensed = false;
  Rml::Style::FontStyle style;
  Rml::Style::FontWeight weight;
  int size = 0;
  int scale = 1;
  Rml::FontFaceHandle fallback = 0;
  Rml::FontMetrics metrics{};
  Rml::Vector2f atlasSize;
  Rml::CallbackTextureSource texture;
};

// The original look's bitmap fonts at every size the documents ask for: the original's (classic)
// or the proportional one, with the original's glyphs for what it lacks. Each glyph lands on whole
// pixels, and the characters the font lacks draw with the look's fallback family (a pixel one) on
// the same baseline, through `engine`.
class BitmapFaces {
public:
  BitmapFaces(Rml::FontEngineInterface& engine, const OriginalLook& look,
              std::optional<BitmapFont> font,
              std::optional<BitmapFont> proportional = std::nullopt);

  [[nodiscard]] bool available() const { return active() != nullptr; }
  // Draws new faces with the original's font instead of the proportional one.
  void useClassic(bool classic) { classic_ = classic; }
  // The context's pixels per dp, which sets how many times larger the bitmap font draws.
  void setDpRatio(float ratio) { dpRatio_ = ratio; }
  // Lets the renderer sample the atlas sharp: filtered, a fractional offset bleeds ink.
  void setBeforeAtlas(std::function<void()> hook) { beforeAtlas_ = std::move(hook); }
  Rml::FontFaceHandle faceHandle(bool dialogue, bool condensed, Rml::Style::FontStyle style,
                                 Rml::Style::FontWeight weight, int size);
  [[nodiscard]] const BitmapFace* face(Rml::FontFaceHandle handle) const;
  [[nodiscard]] int stringWidth(const BitmapFace& face, Rml::StringView string,
                                const Rml::TextShapingContext& shaping,
                                Rml::Character priorCharacter);
  int generateString(Rml::RenderManager& renderManager, const BitmapFace& face,
                     Rml::FontEffectsHandle effectsHandle, Rml::StringView string,
                     Rml::Vector2f position, Rml::ColourbPremultiplied colour, float opacity,
                     const Rml::TextShapingContext& shaping, Rml::TexturedMeshList& meshList);
  void release() { faces_.clear(); }

private:
  [[nodiscard]] Rml::FontFaceHandle fallbackHandle(const BitmapFont& font,
                                                   Rml::Style::FontStyle style,
                                                   Rml::Style::FontWeight weight, int scale);
  [[nodiscard]] const BitmapFont* active() const;

  Rml::FontEngineInterface* engine_;
  const OriginalLook* look_;
  std::optional<BitmapFont> font_;
  std::optional<BitmapFont> proportional_;
  bool classic_ = false;
  float dpRatio_ = 1.0F;
  std::function<void()> beforeAtlas_;
  std::vector<std::unique_ptr<BitmapFace>> faces_;
};

} // namespace dwe::ui
