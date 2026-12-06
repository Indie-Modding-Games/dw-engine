#include <ModelRenderer.hpp>

#include <model/ModelParts.hpp>

#include <format>
#include <optional>
#include <utility>

namespace dwe::render {

namespace {

using assets::AlphaMode;
using assets::SemiTransparency;

constexpr float AverageAlpha = 0.5F;
constexpr float QuarterAlpha = 0.25F;

} // namespace

ModelLighting defaultModelLighting() {
  ModelLighting lighting;
  lighting.ambient = glm::vec3{0.55F};
  lighting.lights[0] = {.direction = glm::normalize(glm::vec3{-0.4F, -1.0F, -0.6F}),
                        .color = glm::vec3{0.6F}};
  lighting.lights[1] = {.direction = glm::normalize(glm::vec3{0.8F, -0.2F, 0.5F}),
                        .color = glm::vec3{0.15F}};
  return lighting;
}

MaterialBlend materialBlend(const assets::ModelMaterial& material) {
  if (material.alphaMode != AlphaMode::Blend) {
    return {};
  }
  switch (material.blending) {
  case SemiTransparency::Average:
    return {.mode = rhi::BlendMode::Alpha, .alpha = AverageAlpha, .translucent = true};
  case SemiTransparency::Add:
    return {.mode = rhi::BlendMode::Additive, .alpha = 1.0F, .translucent = true};
  case SemiTransparency::Subtract:
    return {.mode = rhi::BlendMode::Subtractive, .alpha = 1.0F, .translucent = true};
  case SemiTransparency::AddQuarter:
    return {.mode = rhi::BlendMode::Additive, .alpha = QuarterAlpha, .translucent = true};
  }
  return {};
}

core::Result<std::unique_ptr<ModelRenderer>> ModelRenderer::create(Renderer& renderer) {
  auto pipelines = ModelPipelines::create(renderer);
  if (!pipelines) {
    return std::unexpected{pipelines.error()};
  }
  return std::unique_ptr<ModelRenderer>{
      new ModelRenderer{std::make_unique<ModelParts>(renderer, std::move(*pipelines))}};
}

ModelRenderer::ModelRenderer(std::unique_ptr<ModelParts> parts) : parts_(std::move(parts)) {}

ModelRenderer::~ModelRenderer() {
  parts_->models.forEach([&](ModelHandle /*handle*/, const GpuModel& model) {
    for (const rhi::TextureId texture : model.textures) {
      parts_->renderer.destroyTexture(texture);
    }
  });
}

core::Result<ModelHandle> ModelRenderer::add(const assets::ModelData& model) {
  auto gpu = uploadGeometry(parts_->renderer, model);
  if (!gpu) {
    return std::unexpected{gpu.error()};
  }
  if (auto uploaded = parts_->textures.upload(*gpu); !uploaded) {
    return std::unexpected{uploaded.error()};
  }
  addMaterials(*gpu, model, parts_->renderer.whiteTexture());
  return parts_->models.insert(std::move(*gpu));
}

void ModelRenderer::remove(ModelHandle model) {
  std::optional<GpuModel> gpu = parts_->models.erase(model);
  if (gpu) {
    parts_->textures.release(*gpu);
  }
}

core::Result<void> ModelRenderer::updateImage(ModelHandle model, std::size_t image,
                                              const rhi::Rect& region,
                                              std::span<const std::byte> pixels) {
  GpuModel* gpu = parts_->models.find(model);
  if (gpu == nullptr) {
    return core::fail("model renderer: the model to update is not loaded");
  }
  if (image >= gpu->textures.size()) {
    return core::fail(std::format("model renderer: the model has no image {}", image));
  }
  return parts_->textures.updateImage(*gpu, image, region, pixels);
}

void ModelRenderer::setTextureFilter(TextureFilter filter) {
  parts_->textures.setFilter(filter, parts_->models);
}

TextureFilter ModelRenderer::textureFilter() const {
  return parts_->textures.filter();
}

void ModelRenderer::setUpscaleCache(std::shared_ptr<const UpscaleCache> cache) {
  parts_->textures.setCache(std::move(cache));
}

void ModelRenderer::setUpscaleInBackground(bool on) {
  parts_->textures.setInBackground(on);
}

void ModelRenderer::pollTextures() {
  parts_->textures.poll(parts_->models);
}

std::size_t ModelRenderer::jointCount(ModelHandle model) const {
  const GpuModel* gpu = parts_->models.find(model);
  return gpu != nullptr ? gpu->restJoints.size() : 0;
}

void ModelRenderer::setCamera(const Camera& camera) {
  parts_->frame.setCamera(camera);
}

void ModelRenderer::setLighting(const ModelLighting& lighting) {
  parts_->frame.setLighting(lighting);
}

const ModelLighting& ModelRenderer::lighting() const {
  return parts_->frame.lighting();
}

bool ModelRenderer::submit(const ModelInstance& instance) {
  const GpuModel* gpu = parts_->models.find(instance.model);
  if (gpu == nullptr) {
    return false;
  }
  parts_->frame.submit(instance, gpu->restJoints);
  return true;
}

void ModelRenderer::clear() {
  parts_->frame.clear();
}

Drawer& ModelRenderer::opaque() {
  return parts_->opaque;
}

Drawer& ModelRenderer::translucent() {
  return parts_->translucent;
}

} // namespace dwe::render
