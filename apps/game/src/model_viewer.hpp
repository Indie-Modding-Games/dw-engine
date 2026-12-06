#pragma once

#include <AnimationChibi.hpp>
#include <AnimationPlayer.hpp>
#include <CharacterModel.hpp>
#include <CoreError.hpp>
#include <ModelData.hpp>
#include <ModelRenderer.hpp>
#include <Renderer.hpp>

#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::app {

struct ChibiStyleData;

// How the model viewer shows its characters.
struct ModelViewerStyle {
  // Each animation twice, side by side: as the original and in the chibi style (chibi_style.hpp).
  bool chibi = false;
  // The models turned by this many degrees about the vertical (0 shows their fronts) under a fixed
  // camera, instead of the camera slowly going round.
  std::optional<float> yaw;
  // The view this many world units high (at the models), whatever their size, instead of fitting
  // the tallest and the row: captures of different models share a scale.
  std::optional<float> frame;
};

// A development view (`dwe-game --model-viewer`): each character of the game pack
// (models/<name>.yaml), or species model (<species folder>/model, with models/partner's idle and
// walk), in a row, once per animation (idle, walk, run...), playing in place, under a slowly
// turning camera. It proves model loading, animation and skinning on real content before the field
// scene uses them, and with `--chibi` compares the chibi style with the original.
class ModelViewer {
public:
  // Mounts the packs of `content` plus the game pack at `gamePack`, and loads these characters
  // (asset ids such as models/tamer or a species model).
  static core::Result<std::unique_ptr<ModelViewer>> create(render::Renderer& renderer,
                                                           const std::filesystem::path& content,
                                                           const std::filesystem::path& gamePack,
                                                           std::span<const std::string> characters,
                                                           const ModelViewerStyle& style = {});

  ModelViewer(const ModelViewer&) = delete;
  ModelViewer& operator=(const ModelViewer&) = delete;
  ModelViewer(ModelViewer&&) = delete;
  ModelViewer& operator=(ModelViewer&&) = delete;
  ~ModelViewer() = default;

  // Advances the animations and the camera by seconds and submits this frame's instances for a
  // target this size.
  void update(double seconds, rhi::Extent extent);

  // The scene drawers, in this order: the opaque parts of the models, then the semi-transparent
  // ones.
  [[nodiscard]] render::Drawer& opaqueDrawer() { return models_->opaque(); }
  [[nodiscard]] render::Drawer& translucentDrawer() { return models_->translucent(); }

private:
  struct Actor {
    std::size_t model = 0;
    glm::vec3 position{0.0F};
    std::string animation;
    std::unique_ptr<animation::AnimationPlayer> player;
    bool chibi = false;
  };
  // A loaded model, at a fixed address for its animation players.
  struct LoadedModel {
    std::unique_ptr<assets::ModelData> data;
    animation::ChibiRig rig;
    render::ModelHandle handle;
  };
  // What the camera frames: the row's width and the tallest model.
  struct Framing {
    float rowWidth = 0.0F;
    float tallest = 0.0F;
  };
  // The chibi look's scratch matrices, kept between frames.
  struct ChibiScratch {
    std::vector<glm::mat4> world;
    std::vector<glm::mat4> joints;
  };

  explicit ModelViewer(std::unique_ptr<render::ModelRenderer> models)
      : models_(std::move(models)) {}

  core::Result<void> addRow(const assets::VirtualFileSystem& vfs, const std::string& characterId,
                            std::size_t row, const ChibiStyleData& chibiStyle);
  core::Result<void> placeActors(const assets::CharacterModel& character, std::size_t row,
                                 float spacing, std::size_t looks);

  std::unique_ptr<render::ModelRenderer> models_;
  std::vector<LoadedModel> loaded_;
  ModelViewerStyle style_;
  Framing framing_;
  ChibiScratch chibi_;
  std::vector<Actor> actors_;
  double time_ = 0.0;
};

} // namespace dwe::app
