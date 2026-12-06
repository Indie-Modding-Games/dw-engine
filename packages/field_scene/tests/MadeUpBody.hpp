#pragma once

#include <EvolutionEffects.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

namespace dwe::app::test {

// A made-up body whose bones stand a metre apart up the y axis; faces gives a bone's faces from the
// bone and its height.
class MadeUpBody final : public EvolutionBody {
public:
  using Faces = std::function<std::vector<BodyFace>(std::uint32_t bone, float y)>;

  MadeUpBody(std::uint32_t bones, Faces faces) : bones_(bones), faces_(std::move(faces)) {}

  [[nodiscard]] std::optional<glm::vec3> bonePoint(std::uint32_t bone) const override {
    return glm::vec3{0.0F, heightOf(bone), 0.0F};
  }
  [[nodiscard]] std::vector<BodyFace> boneFaces(std::uint32_t bone) const override {
    return faces_(bone, heightOf(bone));
  }
  [[nodiscard]] std::uint32_t boneCount() const override { return bones_; }

private:
  static float heightOf(std::uint32_t bone) { return 100.0F * static_cast<float>(bone); }

  std::uint32_t bones_ = 0;
  Faces faces_;
};

// A triangle of bone facing +z: its right angle at corner, its legs size long up y and along x.
inline BodyFace triangleFace(std::uint32_t bone, std::uint32_t index, glm::vec3 corner,
                             float size) {
  BodyFace face{.bone = bone, .index = index, .count = 3};
  face.corners = {corner, corner + glm::vec3{0.0F, size, 0.0F},
                  corner + glm::vec3{size, 0.0F, 0.0F}, glm::vec3{0.0F}};
  face.normal = glm::vec3{0.0F, 0.0F, 1.0F};
  return face;
}

} // namespace dwe::app::test
