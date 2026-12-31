#pragma once

#include <CoreError.hpp>
#include <CoreMath.hpp>
#include <ModelData.hpp>
#include <QuadBatch.hpp>
#include <Renderer.hpp>

#include <array>
#include <functional>
#include <memory>
#include <span>
#include <vector>

#include "figures/FigureTexture.hpp"

namespace dwe::app {

// How a creature is seen: the light and the camera of its table, the region of the table's picture
// (left, top, right, bottom) and the height of the ground, in the table's space.
struct FigureView {
  render::ModelLighting light;
  render::Camera camera;
  glm::vec4 region{0.0F};
  float ground = 0.0F;
};

// Where a model of a duel table is drawn: a texture with the model over its own soft shadow. The
// shadow is the model laid flat on the ground, drawn small over itself around a disc.
class FigureStage {
public:
  // `prepare` sets the models' texture filter before the first model.
  static core::Result<std::unique_ptr<FigureStage>>
  create(render::Renderer& renderer, const std::function<void(render::ModelRenderer&)>& prepare);
  FigureStage(const FigureStage&) = delete;
  FigureStage& operator=(const FigureStage&) = delete;
  FigureStage(FigureStage&&) = delete;
  FigureStage& operator=(FigureStage&&) = delete;
  ~FigureStage();

  core::Result<void> show(const assets::ModelData& data, const FigureView& view);
  void clear();
  void draw(const glm::mat4& world, std::span<const glm::mat4> joints,
            std::vector<render::TextureScene>& scenes);

  [[nodiscard]] FigureTexture& figure() { return *figure_; }

private:
  struct Shadow {
    render::TextureId texture;
    render::QuadBatch copies;
    render::QuadBatch whole;
  };
  FigureStage(render::Renderer& renderer, std::unique_ptr<FigureTexture> figure,
              std::unique_ptr<FigureTexture> shape, Shadow shadow);
  void fit();
  void castShadow();

  render::Renderer* renderer_;
  std::unique_ptr<FigureTexture> figure_;
  std::unique_ptr<FigureTexture> shape_;
  Shadow shadow_;
  std::array<render::Drawer*, 1> shadowDrawers_;
  std::array<render::Drawer*, 3> drawers_;
  FigureView view_;
};

} // namespace dwe::app
