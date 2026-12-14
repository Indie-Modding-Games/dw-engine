#pragma once

#include <EffectRunner.hpp>
#include <MapCamera.hpp>
#include <RhiBindless.hpp>
#include <ScenePrims.hpp>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

namespace dwe::app {

struct EffectQuad;
struct FieldCore;
struct OrderedEffect;
struct SceneEffect;
struct TechniqueEffectsState;

// What the effects draw as the original's own primitives (screen
// layers, ribbons), as scene primitives with their own textures: a move's texture with a palette
// row, its texels with STP alone, those without alone, or all opaque (the console mixes only
// STP).
enum class TexelPart : std::uint8_t { All, SemiTransparent, Solid };
struct PrimTexture {
  rhi::TextureId id{};
  glm::vec2 size{1.0F};
};

// A technique's whole-screen veil as "reduce flashes" draws it: an additive one adds a quarter of
// its colour, a bright opaque one only adds a quarter of it; any other quad stays as it is.
[[nodiscard]] game::battle::EffectScreenQuad reducedFlash(game::battle::EffectScreenQuad quad);

class EffectPrims {
public:
  EffectPrims(FieldCore& core, TechniqueEffectsState& techniqueEffectsState)
      : core_(core), techniqueEffectsState_(techniqueEffectsState) {}
  void addEffectPrims(std::vector<ScenePrim>& prims);

private:
  void addQuad(std::vector<ScenePrim>& prims, const SceneEffect& effect, const EffectQuad& quad);
  void addRibbon(std::vector<ScenePrim>& prims, const SceneEffect& effect,
                 const game::battle::EffectRibbon& ribbon, const glm::mat4& toClip);
  void addScreenEffect(std::vector<ScenePrim>& prims, const OrderedEffect& entry,
                       const render::MapCamera& camera);
  std::optional<PrimTexture> effectPrimTexture(const std::string& move, std::int32_t palette,
                                               TexelPart part,
                                               const game::battle::EffectPalettes& palettes);
  FieldCore& core_;
  TechniqueEffectsState& techniqueEffectsState_;
  std::map<std::tuple<std::string, std::int32_t, TexelPart,
                      std::optional<game::battle::EffectPaletteRow>>,
           std::optional<PrimTexture>>
      effectPrimTextures_;
};

} // namespace dwe::app
