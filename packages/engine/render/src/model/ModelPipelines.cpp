#include <dwe/shaders/skinned_model.hpp>

#include <model/ModelPipelines.hpp>
#include <renderer/RendererParts.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

namespace dwe::render {

namespace {

using assets::ModelVertex;

constexpr std::array ModelAttributes{
    rhi::VertexAttribute{.location = 0,
                         .format = rhi::VertexFormat::Float3,
                         .offset = static_cast<std::uint32_t>(offsetof(ModelVertex, position))},
    rhi::VertexAttribute{.location = 1,
                         .format = rhi::VertexFormat::Float3,
                         .offset = static_cast<std::uint32_t>(offsetof(ModelVertex, normal))},
    rhi::VertexAttribute{.location = 2,
                         .format = rhi::VertexFormat::Float2,
                         .offset = static_cast<std::uint32_t>(offsetof(ModelVertex, uv))},
    rhi::VertexAttribute{.location = 3,
                         .format = rhi::VertexFormat::Float4,
                         .offset = static_cast<std::uint32_t>(offsetof(ModelVertex, color))},
    rhi::VertexAttribute{.location = 4,
                         .format = rhi::VertexFormat::Uint16x4,
                         .offset = static_cast<std::uint32_t>(offsetof(ModelVertex, joints))},
    rhi::VertexAttribute{.location = 5,
                         .format = rhi::VertexFormat::Float4,
                         .offset = static_cast<std::uint32_t>(offsetof(ModelVertex, weights))},
};

// The C++ mirror of the shader's Push.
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
  glm::vec2 padding{0.0F};
};
static_assert(offsetof(ModelPush, baseColor) == 16 && offsetof(ModelPush, lift) == 48 &&
                  offsetof(ModelPush, uvOffset) == 64 && sizeof(ModelPush) == 80,
              "must match skinned_model.slang");

constexpr std::array TranslucentModes{rhi::BlendMode::Alpha, rhi::BlendMode::Additive,
                                      rhi::BlendMode::Subtractive};

std::size_t pipelineIndex(const MaterialBlend& blend, bool doubleSided) {
  const std::size_t cull = doubleSided ? 1 : 0;
  if (!blend.translucent) {
    return cull;
  }
  const auto mode = static_cast<std::size_t>(std::ranges::find(TranslucentModes, blend.mode) -
                                             TranslucentModes.begin());
  return 2 + (mode * 2) + cull;
}

core::Result<rhi::GraphicsPipeline> makePipeline(Renderer& renderer, rhi::BlendMode blend,
                                                 bool translucent, bool doubleSided) {
  return renderer.createPipeline(
      {.spirv = shaders::SkinnedModel,
       .vertex = {.stride = sizeof(ModelVertex), .attributes = ModelAttributes},
       .cull = doubleSided ? rhi::CullMode::None : rhi::CullMode::Back,
       .frontFace = rhi::FrontFace::CounterClockwise,
       .depth = {.test = true, .write = !translucent, .compare = rhi::CompareOp::LessOrEqual},
       .blend = blend,
       .name = "skinned model"},
      Pass::Scene);
}

} // namespace

core::Result<ModelPipelines> ModelPipelines::create(Renderer& renderer) {
  ModelPipelines out;
  const auto make = [&](rhi::BlendMode blend, bool translucent) -> core::Result<void> {
    for (const bool doubleSided : {false, true}) {
      auto pipeline = makePipeline(renderer, blend, translucent, doubleSided);
      if (!pipeline) {
        return std::unexpected{pipeline.error()};
      }
      out.pipelines_.push_back(std::move(*pipeline));
    }
    return {};
  };
  if (auto made = make(rhi::BlendMode::Opaque, false); !made) {
    return std::unexpected{made.error()};
  }
  for (const rhi::BlendMode mode : TranslucentModes) {
    if (auto made = make(mode, true); !made) {
      return std::unexpected{made.error()};
    }
  }
  return out;
}

core::Result<std::shared_ptr<const ModelPipelines>> ModelPipelines::shared(Renderer& renderer) {
  std::weak_ptr<const ModelPipelines>& kept = renderer.parts_->modelPipelines;
  if (auto pipelines = kept.lock()) {
    return pipelines;
  }
  auto made = create(renderer);
  if (!made) {
    return std::unexpected{made.error()};
  }
  auto pipelines = std::make_shared<const ModelPipelines>(std::move(*made));
  kept = pipelines;
  return pipelines;
}

const rhi::GraphicsPipeline& ModelPipelines::of(const MaterialBlend& blend,
                                                bool doubleSided) const {
  return pipelines_[pipelineIndex(blend, doubleSided)];
}

void ModelRecorder::record(const GpuModel& model, const PreparedModel& instance,
                           const GpuPrimitive& primitive) {
  constexpr MaterialBlend Added{
      .mode = rhi::BlendMode::Additive, .alpha = 1.0F, .translucent = true};
  record(model, instance, primitive,
         instance.additive ? Added : model.materials[primitive.material].blend);
}

void ModelRecorder::record(const GpuModel& model, const PreparedModel& instance,
                           const GpuPrimitive& primitive, const MaterialBlend& blend) {
  const GpuMaterial& material = model.materials[primitive.material];
  const rhi::GraphicsPipeline& wanted = pipelines_->of(blend, material.doubleSided);
  if (bound_ != &wanted) {
    commands_->bindPipeline(wanted);
    bound_ = &wanted;
  }
  commands_->bindVertexBuffer(model.geometry);
  commands_->bindIndexBuffer(model.geometry, rhi::IndexType::Uint32, model.indexOffset);
  commands_->pushConstants(ModelPush{.joints = instance.joints,
                                     .frame = frameAddress_,
                                     .baseColor = material.baseColor * instance.tint,
                                     .texture = material.texture.index,
                                     .flags = material.flags | (smooth_ ? ModelFlagSmooth : 0U),
                                     .alphaCutoff = material.alphaCutoff,
                                     .blendAlpha = blend.alpha,
                                     .lift = glm::vec4{instance.lift, instance.pale},
                                     .uvOffset = instance.texelOffset / material.texels});
  commands_->drawIndexed(primitive.indexCount, primitive.firstIndex, primitive.vertexOffset);
}

void setModelViewport(rhi::CommandList& commands, const Camera& camera) {
  if (camera.viewport.width > 0.0F && camera.viewport.height > 0.0F) {
    commands.setViewport(camera.viewport);
  }
}

} // namespace dwe::render
