#pragma once

#include <Renderer.hpp>
#include <SlotMap.hpp>

#include <model/ModelDrawers.hpp>
#include <model/ModelFrame.hpp>
#include <model/ModelGpu.hpp>
#include <model/ModelPipelines.hpp>
#include <model/ModelTextures.hpp>

#include <memory>
#include <utility>

namespace dwe::render {

// The pieces of a ModelRenderer, wired together: the models, their textures, the frame's instances
// and the three drawers.
struct ModelParts {
  ModelParts(Renderer& renderer, std::shared_ptr<const ModelPipelines> pipelines)
      : renderer(renderer), pipelines(std::move(pipelines)), textures(renderer),
        opaque({.models = models,
                .frame = frame,
                .textures = textures,
                .pipelines = *this->pipelines}),
        translucent({.models = models,
                     .frame = frame,
                     .textures = textures,
                     .pipelines = *this->pipelines}),
        again({.models = models,
               .frame = frame,
               .textures = textures,
               .pipelines = *this->pipelines}) {}

  Renderer& renderer;
  std::shared_ptr<const ModelPipelines> pipelines;
  SlotMap<GpuModel> models;
  ModelTextures textures;
  ModelFrame frame;
  ModelOpaqueDrawer opaque;
  ModelTranslucentDrawer translucent;
  ModelAgainDrawer again;
};

} // namespace dwe::render
