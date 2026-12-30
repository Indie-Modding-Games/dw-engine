#pragma once

#include <CoreMath.hpp>

#include <model/ModelFrame.hpp>
#include <model/ModelGpu.hpp>

#include <cstddef>
#include <cstdint>

namespace dwe::render {

// skinned_model.slang's push constants, field for field.
struct ModelPush {
  std::uint64_t joints = 0;
  std::uint64_t frame = 0;
  glm::vec4 baseColor{1.0F};
  std::uint32_t texture = 0;
  std::uint32_t flags = 0;
  float alphaCutoff = 0.5F;
  float blendAlpha = 1.0F;
  glm::vec4 lift{0.0F};
  // The texel coordinates' offset in texture units; a texture with one repeats.
  glm::vec2 uvOffset{0.0F};
  glm::vec2 rim{0.0F};
};
static_assert(offsetof(ModelPush, baseColor) == 16 && offsetof(ModelPush, lift) == 48 &&
                  offsetof(ModelPush, uvOffset) == 64 && sizeof(ModelPush) == 80,
              "must match skinned_model.slang");

// What a material of an instance is drawn with; the frame and the blend are the recorder's.
[[nodiscard]] inline ModelPush modelPush(const GpuMaterial& material,
                                         const PreparedModel& instance) {
  return {.joints = instance.joints,
          .baseColor = material.baseColor * instance.tint,
          .texture = material.texture.index,
          .flags = material.flags,
          .alphaCutoff = material.alphaCutoff,
          .lift = glm::vec4{instance.lift, instance.pale},
          .uvOffset = instance.texelOffset / material.texels,
          .rim = instance.rim};
}

} // namespace dwe::render
