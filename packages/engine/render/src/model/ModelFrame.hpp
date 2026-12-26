#pragma once

#include <CoreMath.hpp>
#include <ModelRenderer.hpp>
#include <RenderCamera.hpp>
#include <UploadRing.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace dwe::render {

// An instance taken for the frame, with its joints in the upload ring.
struct PreparedModel {
  ModelHandle model;
  float viewDepth = 0.0F;
  std::uint64_t joints = 0;
  glm::vec4 tint{1.0F};
  glm::vec3 lift{0.0F};
  float pale = 0.0F;
  glm::vec2 texelOffset{0.0F};
  float again = 0.0F;
  bool additive = false;
};

// The model instances of a frame: submitted with their joints, then taken with the camera and the
// lighting into the frame's upload memory.
class ModelFrame {
public:
  void setCamera(const Camera& camera) { camera_ = camera; }
  [[nodiscard]] const Camera& camera() const { return camera_; }
  void setLighting(const ModelLighting& lighting) { lighting_ = lighting; }
  [[nodiscard]] const ModelLighting& lighting() const { return lighting_; }

  // The instance's joints, or the model's rest joints when it brings another count.
  void submit(const ModelInstance& instance, std::span<const glm::mat4> restJoints);
  void clear();
  // Takes the instances submitted so far: the frame's camera and lights and each instance's joints
  // in the upload ring; the instances that do not fit are dropped (logged when that changes).
  void prepare(rhi::UploadRing& ring);
  [[nodiscard]] std::span<const PreparedModel> prepared() const { return prepared_; }
  // The frame's camera and lights in the upload ring.
  [[nodiscard]] std::uint64_t frameAddress() const { return frameAddress_; }

private:
  struct Submitted {
    ModelHandle model;
    glm::mat4 world;
    std::size_t firstJoint = 0;
    std::size_t jointCount = 0;
    glm::vec4 tint{1.0F};
    glm::vec3 lift{0.0F};
    float pale = 0.0F;
    glm::vec2 texelOffset{0.0F};
    float again = 0.0F;
    bool additive = false;
  };

  void prepareInstances(rhi::UploadRing& ring);
  void reportDropped(const rhi::UploadRing& ring, std::size_t submitted);

  Camera camera_;
  ModelLighting lighting_ = defaultModelLighting();
  std::vector<Submitted> submitted_;
  std::vector<glm::mat4> joints_;
  std::vector<PreparedModel> prepared_;
  std::uint64_t frameAddress_ = 0;
  std::size_t droppedLast_ = 0;
};

} // namespace dwe::render
