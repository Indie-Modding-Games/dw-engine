#pragma once

#include <dwe/animation/animation_player.hpp>
#include <dwe/assets/model_data.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>
#include <dwe/render/drawer.hpp>
#include <dwe/render/model_renderer.hpp>
#include <dwe/render/renderer.hpp>
#include <dwe/rhi/types.hpp>

#include <glm/vec3.hpp>

#include <array>
#include <functional>
#include <memory>
#include <span>

#include "new_game_scene_rules.hpp"

namespace dwe::app {

// The new game's scene on black (new_game.c: loadNewGameScene): the old host's model, its lights
// and the camera that looks at it.
class InterviewScene {
public:
  // `prepareModels` sets up the scene's model renderer before the host loads; it may be empty.
  static core::Result<InterviewScene>
  create(render::Renderer& renderer, const assets::VirtualFileSystem& files,
         const NewGameSceneRules& rules,
         const std::function<void(render::ModelRenderer&)>& prepareModels);

  // new_game.c: tickNewGameJijimon: the host faces the player and the questions start.
  void turn();
  // Once per frame: the host's animation and the camera.
  void update(double frameSeconds, rhi::Extent extent);
  [[nodiscard]] std::span<render::Drawer* const> drawers() const { return drawers_; }
  [[nodiscard]] render::ModelRenderer& models() { return *models_; }

private:
  // What the camera needs of the rules (GsSetRefView2, GsSetProjection, DRAWING_OFFSET_Y).
  struct Camera {
    float distance = 0.0F;
    float projection = 0.0F;
    float centreLine = 0.0F;
  };
  // The host's model, its animation and where it stands.
  struct Host {
    InterviewHost rules;
    std::unique_ptr<assets::ModelData> model;
    render::ModelHandle handle{};
    std::unique_ptr<animation::AnimationPlayer> player;
    glm::vec3 position{0.0F};
    float yaw = 0.0F;
  };

  InterviewScene(std::unique_ptr<render::ModelRenderer> models, Host host, Camera camera);

  std::unique_ptr<render::ModelRenderer> models_;
  Host host_;
  Camera camera_;
  std::array<render::Drawer*, 2> drawers_{};
};

} // namespace dwe::app
