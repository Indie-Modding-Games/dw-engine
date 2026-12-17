#pragma once

#include <glm/vec2.hpp>

#include <cstdint>
#include <string_view>

// The console's units and sheets the battle's visuals share.
namespace dwe::app {

// 4096 is 1 in the console's matrices; 128 is 1 in its colours.
inline constexpr float One = 4096.0F;
inline constexpr float ColorOne = 128.0F;
inline constexpr float Percent = 100.0F;
// The sign over a fighter sits at 113 % of its height.
inline constexpr float SignLift = 113.0F;
inline constexpr float AuraRadius = 150.0F;
// The common effect sheet (ETCDAT/DEFEFF.TIM at 768, 384 of the console's VRAM) and the glow of
// effect_common.c: renderFXParticle on it: u 0, v 160 of the page at 768, 256, CLUT row 489.
inline constexpr std::string_view CommonSheet = "texture/etcdat/defeff";
inline constexpr std::int32_t GlowPalette = 1;
inline constexpr glm::vec2 GlowTexel{0.0F, 32.0F};
inline constexpr float GlowTexels = 15.0F;
inline constexpr std::int32_t FlashQuarter = 64;

} // namespace dwe::app
