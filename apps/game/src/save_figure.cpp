#include "save_figure.hpp"

#include <ContentId.hpp>
#include <CoreYaml.hpp>
#include <RenderCamera.hpp>

#include <cmath>
#include <format>

namespace dwe::app {
namespace {

// The figure's strip, three times as wide as tall: the document draws it 72dp by 24dp, so this is
// sharp up to a window four times 720 lines tall.
constexpr std::uint32_t TextureWidth = 288;
constexpr std::uint32_t TextureHeight = 96;
constexpr float Aspect = static_cast<float>(TextureWidth) / static_cast<float>(TextureHeight);
// The species' height (Gabumon's 260 in the species table): the strip shows it whole, head to
// feet, with a little room above for the run's bounce.
constexpr float FigureHeight = 260.F;
constexpr float HalfView = 0.5F * FigureHeight;
// Far away with a narrow view: nearly flat, so it looks the same at either end of its lane.
constexpr float ViewDistance = 20.F * FigureHeight;
// Its lane: the strip's width less about half its body at each end.
constexpr float LaneHalf = (Aspect * HalfView) - (0.7F * FigureHeight);

} // namespace

core::Result<std::unique_ptr<SaveFigure>> SaveFigure::create(render::Renderer& renderer) {
  auto figure = FigureTexture::create(renderer, {.width = TextureWidth, .height = TextureHeight},
                                      FigureTarget::Fixed);
  if (!figure) {
    return std::unexpected{figure.error()};
  }
  return std::unique_ptr<SaveFigure>{new SaveFigure{std::move(*figure)}};
}

SaveFigure::SaveFigure(std::unique_ptr<FigureTexture> figure)
    : figure_(std::move(figure)), gaits_(LaneHalf) {
  // From the side of its lane, level with its middle: the figure runs across the view in profile.
  // The extractor rotates original coordinates (x,y,z) to glTF (x,-y,-z): up is +y, the figure
  // stands on y 0 and faces +z at yaw 0.
  const glm::vec3 middle{0.F, 0.5F * FigureHeight, 0.F};
  figure_->models().setCamera(
      {.view = glm::lookAt(middle + glm::vec3{0.F, 0.F, ViewDistance}, middle, glm::vec3{0, 1, 0}),
       .projection = render::perspective(2.F * std::atan(HalfView / ViewDistance), Aspect,
                                         ViewDistance - (2.F * FigureHeight),
                                         ViewDistance + (2.F * FigureHeight)),
       .viewport = {}});
}

SaveFigure::~SaveFigure() = default;

core::Result<std::string> SaveFigure::species(const assets::VirtualFileSystem& files) {
  return assets::AssetId::parse(FigureAsset)
      .and_then([&files](const assets::AssetId& id) { return files.read(id); })
      .and_then([](const std::vector<std::byte>& bytes) {
        return core::parseYaml(
            std::string_view{reinterpret_cast<const char*>(bytes.data()), bytes.size()});
      })
      .and_then([](const core::YamlNode& root) -> core::Result<std::string> {
        const core::YamlNode* species = root.find("species");
        if (species == nullptr || !species->isScalar() || species->text().empty()) {
          return core::fail(std::format("{}: no species", FigureAsset));
        }
        return species->text();
      });
}

core::Result<void> SaveFigure::load(const assets::VirtualFileSystem& files) {
  const auto species = SaveFigure::species(files);
  if (!species) {
    return std::unexpected{species.error()};
  }
  const auto id =
      assets::AssetId::parse(std::format("digimon/{}/model", assets::contentAssetPath(*species)));
  if (!id) {
    return std::unexpected{id.error()};
  }
  auto data = assets::loadModel(files, *id);
  if (!data) {
    return std::unexpected{data.error()};
  }
  data_ = std::make_unique<assets::ModelData>(std::move(*data));
  pose_.emplace(*data_);
  if (!gaits_.start(*pose_)) {
    pose_.reset();
    data_.reset();
    return core::fail(std::format("{}: no walk, run or idle clip", *species));
  }
  if (auto added = figure_->add(*data_); !added) {
    pose_.reset();
    data_.reset();
    return added;
  }
  static_cast<void>(pose_->advance(0.0F));
  return {};
}

render::TextureScene SaveFigure::scene(double seconds) {
  figure_->models().clear();
  const auto& model = figure_->model();
  if (model && pose_) {
    gaits_.advance(*pose_, static_cast<float>(seconds));
    const auto joints = pose_->jointMatrices();
    joints_.assign(joints.begin(), joints.end());
    const glm::mat4 world =
        glm::rotate(glm::translate(glm::mat4{1.F}, glm::vec3{gaits_.runner().x(), 0.F, 0.F}),
                    gaits_.runner().yaw(),
                    glm::vec3{0.F, 1.F, 0.F});
    figure_->models().submit({.model = *model, .world = world, .joints = joints_});
  }
  return figure_->scene();
}

} // namespace dwe::app
