#pragma once

#include <EffectRunner.hpp>
#include <MapRenderer.hpp>

#include <cstdint>
#include <vector>

#include "battle/BattleGlide.hpp"
#include "battle/SceneEffect.hpp"

namespace dwe::app {

class EffectModels;
class EffectSheets;
struct FieldCore;

struct TechniqueEffectsState {
  // What the effects drew on the battle's last two frames, the frame's number and the time since
  // it began, and what update draws (the last frame's, or a glide to it with smooth motion).
  std::vector<SceneEffect> effectsFrom;
  std::vector<SceneEffect> effectsTo;
  std::uint64_t effectsFrame = 0;
  double effectsSeconds = BattleFrameSeconds;
  std::vector<SceneEffect> effects;
  // The "reduce flashes" option: a technique's whole-screen flash is drawn dimmed (reducedFlash).
  bool reduceFlashes = false;
};

class TechniqueEffects {
public:
  TechniqueEffects(FieldCore& core, EffectSheets& effectSheets, EffectModels& effectModels,
                   TechniqueEffectsState& state)
      : core_(core), effectSheets_(effectSheets), effectModels_(effectModels), state_(state) {}
  // What the techniques' effects drew on the battle's last frame, drawn until replaced: sprites
  // with the move's effect texture, objects of its effect model. Each texture and model loads on
  // first use; one that fails is logged and not drawn.
  // `frame` counts the battle's frames: a new one starts the effects' glide from the last frame's
  // (battle_glide.hpp: blendEffects) while smooth motion is on.
  void setEffects(std::vector<SceneEffect> effects, std::uint64_t frame);
  void addEffectBillboards(std::vector<render::MapBillboard>& billboards);
  void submitEffectModels();

private:
  void addEffectStreak(const game::battle::EffectStreak& streak,
                       std::vector<render::MapBillboard>& billboards);
  void addEffectCloud(const game::battle::EffectCloud& cloud,
                      std::vector<render::MapBillboard>& billboards);
  void addEffectFlash(const game::battle::EffectFlash& flash,
                      std::vector<render::MapBillboard>& billboards);
  FieldCore& core_;
  EffectSheets& effectSheets_;
  EffectModels& effectModels_;
  TechniqueEffectsState& state_;
};

} // namespace dwe::app
