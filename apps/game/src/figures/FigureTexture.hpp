#pragma once

#include <CoreError.hpp>
#include <ModelData.hpp>
#include <ModelRenderer.hpp>
#include <Renderer.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>

namespace dwe::app {

// Whether a figure's texture has a size of its own or follows the window's shape
// (Renderer::createScreenSceneTexture).
enum class FigureTarget : std::uint8_t { Fixed, Screen };

// A model renderer that draws a menu figure into a texture of its own, under the menus' figures'
// light (partner_portrait.cpp), with the one model it shows.
class FigureTexture {
public:
  static core::Result<std::unique_ptr<FigureTexture>> create(render::Renderer& renderer,
                                                             rhi::Extent extent,
                                                             FigureTarget target);
  FigureTexture(const FigureTexture&) = delete;
  FigureTexture& operator=(const FigureTexture&) = delete;
  FigureTexture(FigureTexture&&) = delete;
  FigureTexture& operator=(FigureTexture&&) = delete;
  ~FigureTexture();

  // Adds the figure's model; `data` must outlive the figure.
  core::Result<void> add(const assets::ModelData& data);
  [[nodiscard]] const std::optional<render::ModelHandle>& model() const { return model_; }
  [[nodiscard]] render::TextureId texture() const { return texture_; }
  [[nodiscard]] render::ModelRenderer& models() { return *models_; }
  // The frame's scene of what was submitted to models() since its last clear.
  [[nodiscard]] render::TextureScene scene() const;

private:
  FigureTexture(render::Renderer& renderer, std::unique_ptr<render::ModelRenderer> models,
                render::TextureId texture);

  render::Renderer* renderer_;
  std::unique_ptr<render::ModelRenderer> models_;
  render::TextureId texture_;
  std::array<render::Drawer*, 2> drawers_;
  std::optional<render::ModelHandle> model_;
};

} // namespace dwe::app
