#pragma once

#include <string_view>

#include "mechanics/effects/EffectOp.hpp"
#include "mechanics/effects/EffectSlot.hpp"

// The sub-ops of the effect scripts by kind (battle_effect.c and efe.c), each false for a sub-op
// that is not theirs.
namespace dwe::game::battle {

// Place and turn the running instance (EffectTransformOps.cpp).
bool transformOp(const EffectOp& op, std::string_view name, const EffectArgs& args);
// Compute with vectors and numbers (EffectVectorOps.cpp).
bool vectorOp(const EffectOp& op, std::string_view name, const EffectArgs& args);
// Draw with the slot's texture and model, and keep their state (EffectDrawOps.cpp).
bool drawOp(const EffectOp& op, std::string_view name, const EffectArgs& args);
// battle_effect.c: BTL_tickEFEUVAnimation (EffectDrawOps.cpp).
void tickUvAnims(EffectSlot& slot);
// Read the fighters (EffectFighterOps.cpp).
bool fighterOp(const EffectOp& op, std::string_view name, const EffectArgs& args);
// The hit checks that test the bodies (EffectTouchOps.cpp).
bool touchOp(const EffectOp& op, std::string_view name, const EffectArgs& args);
// The screen's layers, sprites, veils and palettes (EffectScreenOps.cpp).
bool screenOp(const EffectOp& op, std::string_view name, const EffectArgs& args);
// The lines, wireframes and ribbons, and the camera the scripts project with (EffectLineOps.cpp).
bool lineOp(const EffectOp& op, std::string_view name, const EffectArgs& args);
// The textured quads, tubes and waves, the view space and the map's layer (EffectQuadOps.cpp).
bool quadOp(const EffectOp& op, std::string_view name, const EffectArgs& args);
// What is left: the sounds, the sub-effect scripts, random numbers and the hit checks that answer
// from the battle's hits (EffectScriptOps.cpp).
void scriptOp(const EffectOp& op, std::string_view name, const EffectArgs& args);

} // namespace dwe::game::battle
