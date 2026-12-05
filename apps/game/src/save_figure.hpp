#pragma once

#include <AnimationPlayer.hpp>
#include <ModelData.hpp>
#include <ModelRenderer.hpp>
#include <VirtualFileSystem.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "figures/FigureTexture.hpp"
#include "figures/LaneGaits.hpp"
#include "save_indicator.hpp"

namespace dwe::app {

// The save indicator's figure (save_indicator.hpp): a species' model from the player's content,
// whole and small, walking or running in profile back and forth along a short lane (LaneRunner),
// drawn into a strip texture of its own (SaveFigureTexture) the indicator's document shows. It
// draws only while the indicator is on screen.
class SaveFigure {
public:
  // The species the indicator shows: `species` of this document.
  static constexpr std::string_view FigureAsset = "ui/save_indicator/figure";

  static core::Result<std::unique_ptr<SaveFigure>> create(render::Renderer& renderer);
  SaveFigure(const SaveFigure&) = delete;
  SaveFigure& operator=(const SaveFigure&) = delete;
  SaveFigure(SaveFigure&&) = delete;
  SaveFigure& operator=(SaveFigure&&) = delete;
  ~SaveFigure();

  // Loads the species' model and its walk and run; an error when the content lacks them all.
  core::Result<void> load(const assets::VirtualFileSystem& files);

  // The species FigureAsset names.
  static core::Result<std::string> species(const assets::VirtualFileSystem& files);
  [[nodiscard]] bool loaded() const { return figure_->model().has_value(); }
  [[nodiscard]] render::TextureId texture() const { return figure_->texture(); }
  // Its models, for the graphics options (graphics_options.hpp: applyTextureFilter).
  [[nodiscard]] render::ModelRenderer& models() { return figure_->models(); }
  // Moves the run on and gives the frame's scene; only while the indicator is shown.
  render::TextureScene scene(double seconds);

private:
  explicit SaveFigure(std::unique_ptr<FigureTexture> figure);

  // The model's data outlives the player that poses it and the figure's model.
  std::unique_ptr<assets::ModelData> data_;
  std::optional<animation::AnimationPlayer> pose_;
  std::unique_ptr<FigureTexture> figure_;
  std::vector<glm::mat4> joints_;
  LaneGaits gaits_;
};

} // namespace dwe::app
