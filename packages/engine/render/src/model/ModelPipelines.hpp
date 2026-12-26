#pragma once

#include <CommandList.hpp>
#include <CoreError.hpp>
#include <RenderCamera.hpp>
#include <Renderer.hpp>
#include <RhiPipeline.hpp>

#include <model/ModelFrame.hpp>
#include <model/ModelGpu.hpp>

#include <cstdint>
#include <memory>
#include <vector>

namespace dwe::render {

// skinned_model.slang's pipelines: opaque, then each translucent blend, each culled and
// double-sided.
class ModelPipelines {
public:
  // The renderer's one set, built by the first model renderer and shared with the ones after it.
  static core::Result<std::shared_ptr<const ModelPipelines>> shared(Renderer& renderer);
  [[nodiscard]] const rhi::GraphicsPipeline& of(const MaterialBlend& blend, bool doubleSided) const;

private:
  static core::Result<ModelPipelines> create(Renderer& renderer);

  std::vector<rhi::GraphicsPipeline> pipelines_;
};

// Records the primitives of a frame's instances into a pass, binding a pipeline only when it
// changes.
class ModelRecorder {
public:
  ModelRecorder(rhi::CommandList& commands, const ModelPipelines& pipelines,
                std::uint64_t frameAddress, bool smooth)
      : commands_(&commands), pipelines_(&pipelines), frameAddress_(frameAddress), smooth_(smooth) {
  }

  // Blended as its material asks, or as the instance does.
  void record(const GpuModel& model, const PreparedModel& instance, const GpuPrimitive& primitive);
  void record(const GpuModel& model, const PreparedModel& instance, const GpuPrimitive& primitive,
              const MaterialBlend& blend);

private:
  rhi::CommandList* commands_;
  const ModelPipelines* pipelines_;
  std::uint64_t frameAddress_;
  bool smooth_;
  const rhi::GraphicsPipeline* bound_ = nullptr;
};

// The camera's viewport, when it has one.
void setModelViewport(rhi::CommandList& commands, const Camera& camera);

} // namespace dwe::render
