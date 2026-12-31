#include "card_duel/figures/LiveFigure.hpp"

#include <ContentId.hpp>
#include <CoreLog.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <format>
#include <utility>

#include "figures/ImageRegion.hpp"

namespace dwe::app {

namespace {

rhi::Rect rectOf(std::uint32_t x, std::uint32_t y, const std::array<std::uint32_t, 6>& patch) {
  return {.x = static_cast<std::int32_t>(x),
          .y = static_cast<std::int32_t>(y),
          .width = patch[2],
          .height = patch[3]};
}

// The images whose skin has a corner inside a patch's eyes: the others are the same page in other
// colors.
std::vector<std::size_t> imagesWithEyes(const assets::ModelData& model,
                                        const std::array<std::uint32_t, 6>& patch) {
  std::vector<std::size_t> found;
  for (const assets::ModelPrimitive& skin : model.primitives) {
    const auto image = model.materials.at(skin.material).image;
    if (!image || std::ranges::contains(found, *image)) {
      continue;
    }
    const glm::vec2 size{model.images[*image].width, model.images[*image].height};
    if (std::ranges::any_of(skin.vertices, [&](const assets::ModelVertex& vertex) {
          const glm::vec2 at = vertex.uv * size - glm::vec2{patch[4], patch[5]};
          return at.x > 0.0F && at.y > 0.0F && at.x < static_cast<float>(patch[2]) &&
                 at.y < static_cast<float>(patch[3]);
        })) {
      found.push_back(*image);
    }
  }
  return found;
}

render::ModelLighting lightOf(const game::card_duel::FigurePlace& place) {
  render::ModelLighting light{.lights = {}, .ambient = place.ambient};
  for (std::size_t i = 0; i < place.lights.size(); ++i) {
    light.lights[i] = {.direction = glm::normalize(place.lights[i].first),
                       .color = place.lights[i].second};
  }
  return light;
}

} // namespace

core::Result<std::unique_ptr<LiveFigure>>
LiveFigure::create(render::Renderer& renderer,
                   const std::function<void(render::ModelRenderer&)>& prepare) {
  auto stage = FigureStage::create(renderer, prepare);
  if (!stage) {
    return std::unexpected{stage.error()};
  }
  return std::unique_ptr<LiveFigure>{new LiveFigure{std::move(*stage)}};
}

core::Result<void> LiveFigure::load(const assets::VirtualFileSystem& files,
                                    const game::card_duel::FigureTable& table, std::size_t side,
                                    const game::card_duel::FigureCreature* creature,
                                    std::uint32_t seed) {
  unload();
  const game::card_duel::FigurePlace& place = table.places.at(side);
  auto data = assets::loadModelById(
      files, std::format("digimon/{}/model", assets::contentAssetPath(place.species)));
  if (!data) {
    return std::unexpected{data.error()};
  }
  if (data->nodes.empty()) {
    return core::fail(std::format("{}: a model without joints", place.species));
  }
  data_ = std::make_unique<assets::ModelData>(std::move(*data));
  table_ = table;
  side_ = side;
  region_ = figureRegion(place.box);
  eyelids_ = creature != nullptr ? creature->eyelids : std::nullopt;
  eyeImages_ = eyelids_ ? imagesWithEyes(*data_, eyelids_->closed) : std::vector<std::size_t>{};
  lids_ = animation::Eyelids::Open;
  acting_.emplace(*data_, creature != nullptr ? creature->body : animation::ActingBody{}, seed);
  acting_->skinPoints(points_);
  rest_ = reachOf(points_, place.world, table_);
  auto shown = stage_->show(
      *data_, {.light = lightOf(place),
               .camera = {.view = table_.view,
                          .projection = regionProjection(table_.fieldOfViewDegrees, region_),
                          .viewport = {}},
               .region = region_,
               .ground = rest_.low});
  if (!shown) {
    unload();
  }
  return shown;
}

void LiveFigure::unload() {
  acting_.reset();
  stage_->clear();
  data_.reset();
}

void LiveFigure::keepInside() {
  const glm::mat4& world = table_.places[side_].world;
  acting_->skinPoints(points_);
  const float depth = -(table_.view * world[3]).z;
  const glm::vec3 push = pushInside(reachOf(points_, world, table_), rest_, region_, table_, depth);
  acting_->keepWithin(glm::inverse(glm::mat3{world}) * push);
}

void LiveFigure::blink() {
  const animation::Eyelids lids = acting_->eyelids();
  if (!eyelids_ || lids == lids_) {
    return;
  }
  lids_ = lids;
  const auto& patch = lids == animation::Eyelids::Half ? eyelids_->half : eyelids_->closed;
  const rhi::Rect to = rectOf(patch[4], patch[5], patch);
  const rhi::Rect from = lids == animation::Eyelids::Open ? to : rectOf(patch[0], patch[1], patch);
  for (const std::size_t image : eyeImages_) {
    const std::vector<std::byte> pixels = imageRegionOf(data_->images[image], from);
    if (pixels.empty()) {
      continue;
    }
    if (auto updated =
            stage_->figure().models().updateImage(*stage_->figure().model(), image, to, pixels);
        !updated) {
      core::logWarning("[card_duel] eyelids: {}", updated.error().message);
      eyelids_.reset();
      return;
    }
  }
}

void LiveFigure::draw(double seconds, std::vector<render::TextureScene>& scenes) {
  if (!acting_) {
    return;
  }
  acting_->update(seconds);
  keepInside();
  blink();
  stage_->draw(table_.places[side_].world, acting_->joints(), scenes);
}

} // namespace dwe::app
