#include "card_duel/figures/FigureStage.hpp"

#include <SceneTextures.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

#include "card_duel/figures/FigureGeometry.hpp"

namespace dwe::app {

namespace {

// Until a duel opens nothing is drawn: the textures are only names for the UI.
constexpr rhi::Extent Unused{.width = 2, .height = 2};
// The shadow: its shape drawn over itself around a disc, as strong as this where all of it falls.
constexpr int ShadowCopies = 20;
// Of the figure's size: soft as it is, nobody sees that it is small.
constexpr float ShadowSize = 0.25F;
constexpr float ShadowRadius = 9.0F;
constexpr float ShadowStrength = 0.6F;
constexpr glm::vec4 ShadowColor{0.02F, 0.03F, 0.08F, 1.0F};
// How far the shadow lies over the ground, in the table's units.
constexpr float OverGround = 0.02F;

} // namespace

core::Result<std::unique_ptr<FigureStage>>
FigureStage::create(render::Renderer& renderer,
                    const std::function<void(render::ModelRenderer&)>& prepare) {
  auto figure = FigureTexture::create(renderer, Unused, FigureTarget::Fixed);
  if (!figure) {
    return std::unexpected{figure.error()};
  }
  auto shape = FigureTexture::create(renderer, Unused, FigureTarget::Fixed);
  if (!shape) {
    return std::unexpected{shape.error()};
  }
  auto copies = render::QuadBatch::create(renderer);
  if (!copies) {
    return std::unexpected{copies.error()};
  }
  auto whole = render::QuadBatch::create(renderer);
  if (!whole) {
    return std::unexpected{whole.error()};
  }
  auto shadow = renderer.sceneTextures().create(Unused);
  if (!shadow) {
    return std::unexpected{shadow.error()};
  }
  prepare((*figure)->models());
  (*figure)->models().setUpscaleInBackground(true);
  // Only its outline is seen.
  (*shape)->models().setTextureFilter(render::TextureFilter::Nearest);
  return std::unique_ptr<FigureStage>{new FigureStage{
      renderer, std::move(*figure), std::move(*shape),
      Shadow{.texture = *shadow, .copies = std::move(*copies), .whole = std::move(*whole)}}};
}

FigureStage::FigureStage(render::Renderer& renderer, std::unique_ptr<FigureTexture> figure,
                         std::unique_ptr<FigureTexture> shape, Shadow shadow)
    : renderer_(&renderer), figure_(std::move(figure)), shape_(std::move(shape)),
      shadow_(std::move(shadow)), shadowDrawers_{&shadow_.copies},
      drawers_{&shadow_.whole, &figure_->models().opaque(), &figure_->models().translucent()} {
  shape_->models().setLighting({.lights = {}, .ambient = glm::vec3{1.0F}});
}

FigureStage::~FigureStage() {
  renderer_->destroyTexture(shadow_.texture);
}

core::Result<void> FigureStage::show(const assets::ModelData& data, const FigureView& view) {
  clear();
  view_ = view;
  for (FigureTexture* each : {figure_.get(), shape_.get()}) {
    if (auto added = each->add(data); !added) {
      clear();
      return added;
    }
    each->models().setCamera(view.camera);
  }
  figure_->models().setLighting(view.light);
  return {};
}

void FigureStage::clear() {
  for (FigureTexture* each : {figure_.get(), shape_.get()}) {
    each->models().clear();
    each->removeModel();
    renderer_->sceneTextures().resize(each->texture(), Unused);
  }
  renderer_->sceneTextures().resize(shadow_.texture, Unused);
}

// Its textures have the pixels the window gives its region.
void FigureStage::fit() {
  const rhi::Extent window = renderer_->targetExtent();
  const float scale = std::min(static_cast<float>(window.width) / TablePicture.x,
                               static_cast<float>(window.height) / TablePicture.y);
  const auto sized = [&](float part) {
    return rhi::Extent{.width = static_cast<std::uint32_t>(std::max(
                           std::round((view_.region.z - view_.region.x) * scale * part), 2.0F)),
                       .height = static_cast<std::uint32_t>(std::max(
                           std::round((view_.region.w - view_.region.y) * scale * part), 2.0F))};
  };
  renderer_->sceneTextures().resize(figure_->texture(), sized(1.0F));
  renderer_->sceneTextures().resize(shape_->texture(), sized(ShadowSize));
  renderer_->sceneTextures().resize(shadow_.texture, sized(ShadowSize));
}

void FigureStage::castShadow() {
  shadow_.copies.clear();
  shadow_.whole.clear();
  const auto small = renderer_->textureExtent(shadow_.texture);
  const auto large = renderer_->textureExtent(figure_->texture());
  if (!small || !large) {
    return;
  }
  const glm::vec2 size{small->width, small->height};
  const float radius = ShadowRadius * size.y / (view_.region.w - view_.region.y);
  glm::vec4 color = ShadowColor;
  color.a = 1.0F - std::pow(1.0F - ShadowStrength, 1.0F / static_cast<float>(ShadowCopies));
  for (int i = 0; i < ShadowCopies; ++i) {
    const float out = radius * std::sqrt((static_cast<float>(i) + 0.5F) / ShadowCopies);
    const float angle = static_cast<float>(i) * std::numbers::pi_v<float> * 0.763932F;
    shadow_.copies.add({.position = glm::vec2{std::cos(angle), std::sin(angle)} * out,
                        .size = size,
                        .color = color,
                        .texture = shape_->texture()});
  }
  shadow_.whole.add({.size = glm::vec2{large->width, large->height}, .texture = shadow_.texture});
}

void FigureStage::draw(const glm::mat4& world, std::span<const glm::mat4> joints,
                       std::vector<render::TextureScene>& scenes) {
  fit();
  for (FigureTexture* each : {figure_.get(), shape_.get()}) {
    each->models().clear();
    each->models().pollTextures();
  }
  figure_->models().submit({.model = *figure_->model(), .world = world, .joints = joints});
  shape_->models().submit(
      {.model = *shape_->model(),
       .world = shadowOnGround(view_.light.lights[0].direction, view_.ground + OverGround) * world,
       .joints = joints});
  castShadow();
  scenes.push_back(shape_->scene());
  scenes.push_back({.target = shadow_.texture, .drawers = shadowDrawers_, .keep = false});
  scenes.push_back({.target = figure_->texture(), .drawers = drawers_, .keep = false});
}

} // namespace dwe::app
