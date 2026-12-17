#pragma once

#include <CoreMath.hpp>
#include <RulesetRandom.hpp>
#include <ScenePrims.hpp>

#include <glm/glm.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

namespace dwe::app {

// The original's fixed point: 4096 is 1.
inline constexpr std::int32_t DeathOne = 4096;
// Colours of 0x80 are 1 on a textured primitive.
inline constexpr float DeathTexturedOne = 128.0F;
inline constexpr float DeathTurnRadians = 2.0F * 3.14159265358979323846F;
// A body or an egg drawn whole: all 16 of its shares.
inline constexpr std::int32_t DeathFullShare = 16;
// DOOA_tickRebirth: the egg hatches at 132; the flash on it ends and the egg swaps at 152.
inline constexpr std::int32_t DeathHatchFrame = 132;
inline constexpr std::int32_t DeathSwapFrame = 152;

// The effects' own rand().
[[nodiscard]] inline std::int32_t deathRoll(ruleset::Random& random) {
  return static_cast<std::int32_t>(random.next());
}

[[nodiscard]] inline glm::ivec3 toOriginalPoint(glm::vec3 world) {
  const glm::vec3 original = core::fromOriginalAxes(world);
  return {static_cast<std::int32_t>(std::lround(original.x)),
          static_cast<std::int32_t>(std::lround(original.y)),
          static_cast<std::int32_t>(std::lround(original.z))};
}

[[nodiscard]] inline glm::vec3 toWorldPoint(glm::vec3 original) {
  return core::fromOriginalAxes(original);
}

[[nodiscard]] inline glm::vec3 toWorldPoint(glm::ivec3 original) {
  return core::fromOriginalAxes(glm::vec3{original});
}

[[nodiscard]] inline float meanPointDepth(const ScenePrimFrame& frame,
                                          std::span<const glm::vec3> points) {
  float sum = 0.0F;
  for (const glm::vec3& point : points) {
    sum += frame.depth(point);
  }
  return sum / static_cast<float>(points.size());
}

// A face of the effects, alpha blended.
[[nodiscard]] inline ScenePrim facePrim(const ScenePrimFrame& frame, std::uint8_t count,
                                        const std::array<glm::vec3, 4>& corners,
                                        const std::array<glm::vec2, 4>& uvs, rhi::TextureId texture,
                                        glm::vec4 color) {
  ScenePrim prim{.shape = count == 4 ? ScenePrim::Shape::Quad : ScenePrim::Shape::Triangle,
                 .color = color,
                 .texture = texture,
                 .blend = ScenePrimBlend::Alpha};
  for (std::size_t i = 0; i < count; ++i) {
    prim.corners.at(i) = {.clip = frame.clip(corners.at(i)), .uv = uvs.at(i)};
  }
  return prim;
}

} // namespace dwe::app
