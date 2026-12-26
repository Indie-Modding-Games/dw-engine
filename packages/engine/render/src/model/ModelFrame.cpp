#include <CoreLog.hpp>

#include <model/ModelFrame.hpp>

#include <array>

namespace dwe::render {

namespace {

// The C++ mirror of the shader's Frame (std430).
struct alignas(16) ModelGpuLight {
  glm::vec4 direction;
  glm::vec4 color;
};
struct alignas(16) GpuFrame {
  glm::mat4 viewProjection;
  std::array<ModelGpuLight, 3> lights;
  glm::vec4 ambient;
};

// A light's direction, normalised; a zero direction (a light that is off) stays zero instead of
// becoming NaN.
glm::vec3 lightDirection(const glm::vec3& direction) {
  const float length = glm::length(direction);
  return length > 0.0F ? direction / length : glm::vec3{0.0F};
}

GpuFrame gpuFrame(const Camera& camera, const ModelLighting& lighting) {
  GpuFrame frame{.viewProjection = camera.viewProjection(),
                 .lights = {},
                 .ambient = glm::vec4{lighting.ambient, 0}};
  for (std::size_t i = 0; i < frame.lights.size(); ++i) {
    frame.lights[i] = {.direction = glm::vec4{lightDirection(lighting.lights[i].direction), 0.0F},
                       .color = glm::vec4{lighting.lights[i].color, 0.0F}};
  }
  return frame;
}

} // namespace

void ModelFrame::submit(const ModelInstance& instance, std::span<const glm::mat4> restJoints) {
  const std::size_t count = restJoints.size();
  const std::span<const glm::mat4> joints =
      instance.joints.size() == count ? instance.joints : restJoints;
  const std::size_t first = joints_.size();
  for (const glm::mat4& joint : joints) {
    joints_.push_back(instance.world * joint);
  }
  submitted_.push_back({.model = instance.model,
                        .world = instance.world,
                        .firstJoint = first,
                        .jointCount = count,
                        .tint = instance.tint,
                        .lift = instance.lift,
                        .pale = instance.pale,
                        .texelOffset = instance.texelOffset,
                        .again = instance.again,
                        .additive = instance.additive});
}

void ModelFrame::clear() {
  submitted_.clear();
  joints_.clear();
}

void ModelFrame::prepare(rhi::UploadRing& ring) {
  prepared_.clear();
  frameAddress_ = 0;
  const std::size_t submitted = submitted_.size();
  if (submitted == 0) {
    clear();
    return;
  }
  const GpuFrame frame = gpuFrame(camera_, lighting_);
  if (const auto frameData = ring.upload(std::span<const GpuFrame>{&frame, 1})) {
    frameAddress_ = frameData->address;
    prepareInstances(ring);
  }
  reportDropped(ring, submitted);
  clear();
}

// Each instance's joints in their own allocation: when the ring is full, the instances that fit
// still draw.
void ModelFrame::prepareInstances(rhi::UploadRing& ring) {
  for (const Submitted& instance : submitted_) {
    const auto joints = ring.upload(
        std::span<const glm::mat4>{joints_}.subspan(instance.firstJoint, instance.jointCount));
    if (!joints) {
      break;
    }
    prepared_.push_back({.model = instance.model,
                         .viewDepth = (camera_.view * instance.world[3]).z,
                         .joints = joints->address,
                         .tint = instance.tint,
                         .lift = instance.lift,
                         .pale = instance.pale,
                         .texelOffset = instance.texelOffset,
                         .again = instance.again,
                         .additive = instance.additive});
  }
}

void ModelFrame::reportDropped(const rhi::UploadRing& ring, std::size_t submitted) {
  const std::size_t dropped = submitted - prepared_.size();
  if (dropped == droppedLast_) {
    return;
  }
  if (dropped > 0) {
    core::logError(
        "models: {} of {} instances not drawn: the upload ring is full ({} of {} bytes used)",
        dropped, submitted, ring.used(), ring.bytesPerFrame());
  } else {
    core::logInfo("models: every instance fits in the upload ring again");
  }
  droppedLast_ = dropped;
}

} // namespace dwe::render
