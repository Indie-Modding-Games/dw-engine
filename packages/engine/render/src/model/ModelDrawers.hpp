#pragma once

#include <RenderDrawer.hpp>
#include <SlotMap.hpp>

#include <model/ModelFrame.hpp>
#include <model/ModelGpu.hpp>
#include <model/ModelPipelines.hpp>
#include <model/ModelTextures.hpp>

#include <vector>

namespace dwe::render {

// What the model drawers read: the models, the frame's instances, the texture filter and the
// pipelines.
struct ModelDrawSource {
  const SlotMap<GpuModel>& models;
  ModelFrame& frame;
  const ModelTextures& textures;
  const ModelPipelines& pipelines;

  [[nodiscard]] ModelRecorder recorder(rhi::CommandList& commands) const {
    return {commands, pipelines, frame.frameAddress(), textures.filter() != TextureFilter::Nearest};
  }
};

// Draws the opaque and alpha-masked primitives; its prepare() takes the frame's instances.
class ModelOpaqueDrawer final : public Drawer {
public:
  explicit ModelOpaqueDrawer(const ModelDrawSource& source) : source_(source) {}
  void prepare(PrepareContext& context) override;
  void draw(DrawContext& context) override;

private:
  ModelDrawSource source_;
};

// Draws the semi-transparent primitives (and every primitive of an additive instance), sorted back
// to front per instance by its origin's view-space depth.
class ModelTranslucentDrawer final : public Drawer {
public:
  explicit ModelTranslucentDrawer(const ModelDrawSource& source) : source_(source) {}
  void draw(DrawContext& context) override;

private:
  struct Translucent {
    float viewDepth = 0.0F;
    const GpuModel* model = nullptr;
    const PreparedModel* instance = nullptr;
    const GpuPrimitive* primitive = nullptr;
  };

  void collect();

  ModelDrawSource source_;
  std::vector<Translucent> scratch_;
};

// Draws the opaque and alpha-masked primitives of the instances that ask for it a second time,
// blended by how strongly they ask.
class ModelAgainDrawer final : public Drawer {
public:
  explicit ModelAgainDrawer(const ModelDrawSource& source) : source_(source) {}
  void draw(DrawContext& context) override;

private:
  ModelDrawSource source_;
};

} // namespace dwe::render
