#pragma once

#include <ModelData.hpp>
#include <ModelRenderer.hpp>
#include <VirtualFileSystem.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>

#include "figures/FigureTexture.hpp"

namespace dwe::app {

// The texture the player page's medal view shows the medal in (pause_menu's #medal-figure).
inline constexpr std::string_view MedalFigureTexture = "runtime/medal-figure";

// The medal that turns in the right box of the medals page (game_menu.c: renderDigiviceMedals,
// map_object.c: initializeMedalModel, activateMedalTexture): ETCNA/MEDAL.TMD with the selected
// medal's face, turning about its y axis, seen from the original's MEDAL_VIEW into a texture of
// the whole 320 x 240 screen, which the page lays over itself. It draws only while the page shows
// a held medal.
class MedalFigure {
public:
  static core::Result<std::unique_ptr<MedalFigure>> create(render::Renderer& renderer);
  MedalFigure(const MedalFigure&) = delete;
  MedalFigure& operator=(const MedalFigure&) = delete;
  MedalFigure(MedalFigure&&) = delete;
  MedalFigure& operator=(MedalFigure&&) = delete;
  ~MedalFigure();

  // Loads the medal model (initializeMedalModel); an error when the content lacks it.
  core::Result<void> load(const assets::VirtualFileSystem& files);
  [[nodiscard]] bool loaded() const { return figure_->model().has_value(); }
  [[nodiscard]] render::TextureId texture() const { return figure_->texture(); }
  // Its models, for the graphics options (graphics_options.hpp: applyTextureFilter).
  [[nodiscard]] render::ModelRenderer& models() { return figure_->models(); }
  // Puts medal `medal`'s face on the model, when it is not the one on it (activateMedalTexture).
  void show(std::int32_t medal);
  // Turns the medal by the frame's time and gives the frame's scene; only while it is shown.
  render::TextureScene scene(double seconds);

private:
  explicit MedalFigure(std::unique_ptr<FigureTexture> figure);

  std::unique_ptr<assets::ModelData> data_;
  // After the data: the model leaves the renderer before its data goes.
  std::unique_ptr<FigureTexture> figure_;
  // The face on the model; none until one is shown.
  std::optional<std::int32_t> medal_;
  // MEDAL_ROTATION.vy and the time toward its next turn.
  std::int32_t turn_ = 0;
  double turnSeconds_ = 0.0;
};

} // namespace dwe::app
