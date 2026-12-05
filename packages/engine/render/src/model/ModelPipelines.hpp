#pragma once

#include <CommandList.hpp>
#include <CoreError.hpp>
#include <RenderCamera.hpp>
#include <Renderer.hpp>
#include <RhiPipeline.hpp>

#include <model/ModelFrame.hpp>
#include <model/ModelGpu.hpp>

#include <cstdint>
#include <vector>

namespace dwe::render {

// skinned_model.slang's pipelines: opaque, then each translucent blend, each culled and
// double-sided.
class ModelPipelines {
public:
  static core::Result<ModelPipelines> create(Renderer& renderer);
  [[nodiscard]] const rhi::GraphicsPipeline& of(const MaterialBlend& blend, bool doubleSided) const;

private:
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

  void record(const GpuModel& model, const PreparedModel& instance, const GpuPrimitive& primitive);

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
