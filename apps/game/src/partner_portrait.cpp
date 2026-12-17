#include "partner_portrait.hpp"

#include <ContentId.hpp>
#include <ModelData.hpp>
#include <PartnerClipFallbacks.hpp>
#include <RenderCamera.hpp>

#include <cmath>
#include <format>

namespace dwe::app {
namespace {

// The original's screen, which the menu's page shows the figure in.
constexpr std::uint32_t PortraitScreenWidth = 320;
constexpr std::uint32_t PortraitScreenHeight = 240;

} // namespace

core::Result<std::unique_ptr<PartnerPortrait>> PartnerPortrait::create(render::Renderer& renderer) {
  // Drawn at the window's size, not the original's: the page shows it up to the window's height.
  auto figure = FigureTexture::create(
      renderer, {.width = PortraitScreenWidth, .height = PortraitScreenHeight},
      FigureTarget::Screen);
  if (!figure)
    return std::unexpected{figure.error()};
  // It loads while the game runs (a save's first frame, an evolution): its textures are upscaled in
  // the background, smooth until then, so the frame never waits for them (#325).
  (*figure)->models().setUpscaleInBackground(true);
  return std::unique_ptr<PartnerPortrait>{new PartnerPortrait{std::move(*figure)}};
}

PartnerPortrait::PartnerPortrait(std::unique_ptr<FigureTexture> figure)
    : figure_(std::move(figure)) {
  // The extractor rotates original coordinates (x,y,z) to glTF (x,-y,-z).
  figure_->models().setCamera(
      {.view = glm::lookAt(glm::vec3{1300, 0, 3280}, glm::vec3{0}, glm::vec3{0, 1, 0}),
       .projection = render::perspective(2.F * std::atan(120.F / 512.F),
                                         static_cast<float>(PortraitScreenWidth) /
                                             static_cast<float>(PortraitScreenHeight),
                                         10.F, 20000.F),
       .viewport = {}});
}

core::Result<void> PartnerPortrait::load(const assets::VirtualFileSystem& files,
                                         std::string_view species, const assets::RaiseRow& raise,
                                         float scale, const assets::CharacterModel* partnerClips) {
  clear();
  const auto id =
      assets::AssetId::parse(std::format("digimon/{}/model", assets::contentAssetPath(species)));
  if (!id)
    return std::unexpected{id.error()};
  auto data = assets::loadModel(files, *id);
  if (!data)
    return std::unexpected{data.error()};
  if (partnerClips != nullptr)
    static_cast<void>(
        assets::addClipStandIns(*data, partnerClipFallbacks(*partnerClips, [&](std::uint32_t clip) {
          return data->findClip(clip) != nullptr;
        })));
  data_ = std::make_unique<assets::ModelData>(std::move(*data));
  pose_.emplace(*data_);
  clip_ = 0;
  if (!pose_->play(clip_)) {
    clear();
    return core::fail("Status model has no idle clip 0");
  }
  // The extracted clip's time zero already represents the original's first tick.
  if (auto added = figure_->add(*data_); !added) {
    clear();
    return added;
  }
  static_cast<void>(pose_->advance(0.0F));
  const auto joints = pose_->jointMatrices();
  joints_.assign(joints.begin(), joints.end());
  world_ = glm::scale(glm::translate(glm::mat4{1.F}, glm::vec3{static_cast<float>(raise.view[0]),
                                                               -static_cast<float>(raise.view[1]),
                                                               -static_cast<float>(raise.view[2])}),
                      glm::vec3{scale});
  return {};
}

void PartnerPortrait::play(std::uint32_t clip) {
  if (!pose_ || clip == clip_)
    return;
  clip_ = clip;
  if (!pose_->play(clip))
    static_cast<void>(pose_->play(0));
}

void PartnerPortrait::clear() {
  figure_->models().clear();
  figure_->removeModel();
  pose_.reset();
  data_.reset();
  clip_ = 0;
  joints_.clear();
}

render::TextureScene PartnerPortrait::scene(double seconds) {
  figure_->models().pollTextures();
  figure_->models().clear();
  if (pose_) {
    // The clip's root motion is left out: the model stays at its place on the page.
    static_cast<void>(pose_->advance(static_cast<float>(seconds)));
    if (pose_->finished()) {
      static_cast<void>(pose_->play(*pose_->clip()));
      static_cast<void>(pose_->advance(0.0F));
    }
    const auto joints = pose_->jointMatrices();
    joints_.assign(joints.begin(), joints.end());
  }
  if (const auto& model = figure_->model())
    figure_->models().submit({.model = *model, .world = world_, .joints = joints_});
  return figure_->scene();
}

} // namespace dwe::app
