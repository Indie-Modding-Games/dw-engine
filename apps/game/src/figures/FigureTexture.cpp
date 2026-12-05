#include "figures/FigureTexture.hpp"

#include <glm/geometric.hpp>

namespace dwe::app {

core::Result<std::unique_ptr<FigureTexture>> FigureTexture::create(render::Renderer& renderer,
                                                                   rhi::Extent extent,
                                                                   FigureTarget target) {
  auto models = render::ModelRenderer::create(renderer);
  if (!models) {
    return std::unexpected{models.error()};
  }
  auto texture = target == FigureTarget::Screen ? renderer.createScreenSceneTexture(extent)
                                                : renderer.createSceneTexture(extent);
  if (!texture) {
    return std::unexpected{texture.error()};
  }
  return std::unique_ptr<FigureTexture>{new FigureTexture{renderer, std::move(*models), *texture}};
}

FigureTexture::FigureTexture(render::Renderer& renderer,
                             std::unique_ptr<render::ModelRenderer> models,
                             render::TextureId texture)
    : renderer_(&renderer), models_(std::move(models)), texture_(texture),
      drawers_{&models_->opaque(), &models_->translucent()} {
  render::ModelLighting light{};
  light.ambient = glm::vec3{0.5F};
  light.lights[0] = {.direction = glm::normalize(glm::vec3{100, -100, -100}),
                     .color = glm::vec3{0.5F}};
  models_->setLighting(light);
}

FigureTexture::~FigureTexture() {
  models_->clear();
  if (model_) {
    models_->remove(*model_);
  }
  renderer_->destroyTexture(texture_);
}

core::Result<void> FigureTexture::add(const assets::ModelData& data) {
  auto model = models_->add(data);
  if (!model) {
    return std::unexpected{model.error()};
  }
  model_ = *model;
  return {};
}

render::TextureScene FigureTexture::scene() const {
  return {.target = texture_, .drawers = drawers_, .keep = false};
}

} // namespace dwe::app
