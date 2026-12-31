#include "medal_figure.hpp"

#include <CoreLog.hpp>
#include <CoreMath.hpp>
#include <RenderCamera.hpp>

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstddef>
#include <format>
#include <numbers>
#include <vector>

#include "common.hpp"
#include "figures/ImageRegion.hpp"
#include "medal_sheet.hpp"

namespace dwe::app {
namespace {

constexpr std::string_view MedalModel = "model/etcna/medal";
// The original's screen.
constexpr std::uint32_t MedalScreenWidth = 320;
constexpr std::uint32_t MedalScreenHeight = 240;
// game_menu.c: MEDAL_VIEW looks from (-1050, 220, -10000) at (-1050, 220, 0), with the projection
// distance 0x400 (GsSetProjection), in the original's axes (y down, turned to the world's).
constexpr glm::vec3 ViewFrom{-1050.F, -220.F, 10000.F};
constexpr glm::vec3 ViewAt{-1050.F, -220.F, 0.F};
constexpr float ProjectionDistance = 1024.F;

} // namespace

core::Result<std::unique_ptr<MedalFigure>> MedalFigure::create(render::Renderer& renderer) {
  auto figure = FigureTexture::create(
      renderer, {.width = MedalScreenWidth, .height = MedalScreenHeight}, FigureTarget::Screen);
  if (!figure) {
    return std::unexpected{figure.error()};
  }
  return std::unique_ptr<MedalFigure>{new MedalFigure{std::move(*figure)}};
}

MedalFigure::MedalFigure(std::unique_ptr<FigureTexture> figure) : figure_(std::move(figure)) {
  const float halfHeight = 0.5F * static_cast<float>(MedalScreenHeight);
  figure_->models().setCamera(
      {.view = glm::lookAt(ViewFrom, ViewAt, glm::vec3{0, 1, 0}),
       .projection = render::perspective(2.F * std::atan(halfHeight / ProjectionDistance),
                                         static_cast<float>(MedalScreenWidth) /
                                             static_cast<float>(MedalScreenHeight),
                                         10.F, 20000.F),
       .viewport = {}});
}

MedalFigure::~MedalFigure() = default;

core::Result<void> MedalFigure::load(const assets::VirtualFileSystem& files) {
  auto data = assets::loadModelById(files, MedalModel);
  if (!data) {
    return std::unexpected{data.error()};
  }
  if (data->images.empty()) {
    return core::fail(std::format("{}: no image", MedalModel));
  }
  data_ = std::make_unique<assets::ModelData>(std::move(*data));
  if (auto added = figure_->add(*data_); !added) {
    data_.reset();
    return added;
  }
  medal_.reset();
  return {};
}

void MedalFigure::show(std::int32_t medal) {
  if (!figure_->model() || !data_ || medal_ == medal) {
    return;
  }
  const std::vector<std::byte> face = imageRegionOf(data_->images.front(), medalFace(medal));
  if (face.empty()) {
    core::logWarning("medal figure: no face for medal {}", medal);
    return;
  }
  if (auto updated = figure_->models().updateImage(*figure_->model(), 0, MedalSlot, face);
      !updated) {
    core::logWarning("medal figure: {}", updated.error().message);
    return;
  }
  core::logDebug("[port:menus] activateMedalTexture (map_object.c:1193): medal {}", medal);
  medal_ = medal;
}

render::TextureScene MedalFigure::scene(double seconds) {
  figure_->models().clear();
  if (const auto& model = figure_->model()) {
    turnSeconds_ += seconds;
    while (turnSeconds_ >= OriginalFrameSeconds) {
      turnSeconds_ -= OriginalFrameSeconds;
      turn_ = (turn_ + MedalTurnPerFrame) % core::OriginalAnglePerTurn;
    }
    // The original's y turn is the world's the other way (core::fromOriginalAxes flips y and z).
    const float yaw = -static_cast<float>(turn_) * 2.F * std::numbers::pi_v<float> /
                      static_cast<float>(core::OriginalAnglePerTurn);
    figure_->models().submit({.model = *model,
                              .world = glm::rotate(glm::mat4{1.F}, yaw, glm::vec3{0.F, 1.F, 0.F}),
                              .joints = {}});
  }
  return figure_->scene();
}

} // namespace dwe::app
