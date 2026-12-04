#pragma once

#include <dwe/core/error.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/render/renderer.hpp>
#include <dwe/rhi/types.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/ui/ui.hpp>

#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "flow/new_game/InterviewScene.hpp"
#include "flow/new_game/InterviewScript.hpp"
#include "new_game_scene_rules.hpp"

namespace dwe::app {

// The new game's opening before the first map (main.c: newGameScene): the old host on black
// (InterviewScene) asks the player about themselves (InterviewScript, the lines of MAPHEAD's table
// 0x4D6); the answers pick the partner, and the player names themselves and the partner in the
// naming box. Then it fades out and the game starts with the choice (main.c: main).
class NewGameInterview {
public:
  // `prepareModels` sets up the scene's model renderer before the host loads (the graphics
  // options' texture filter and upscale cache); it may be empty.
  static core::Result<std::unique_ptr<NewGameInterview>>
  create(render::Renderer& renderer, ui::Ui& ui, const assets::VirtualFileSystem& files,
         NewGameSceneRules rules, game::story::SoundPort* sound,
         const std::function<void(render::ModelRenderer&)>& prepareModels = {});
  ~NewGameInterview();
  NewGameInterview(const NewGameInterview&) = delete;
  NewGameInterview& operator=(const NewGameInterview&) = delete;
  NewGameInterview(NewGameInterview&&) = delete;
  NewGameInterview& operator=(NewGameInterview&&) = delete;

  // One engine tick: the player's buttons and the scene's frame count.
  void tick(const input::InputState& input);
  // What the keyboard typed, for the naming box while it is open (takesText).
  [[nodiscard]] bool takesText() const { return script_.naming().isOpen(); }
  void type(std::string_view text, bool enter) { script_.naming().type(text, enter); }
  // The UI API's story presses and naming asks (InterviewScript::press, NamingBox::ask).
  bool pressStory(const StoryPress& press) { return script_.press(press); }
  bool askNaming(const NamingAsk& ask) { return script_.naming().ask(ask); }
  // Once per frame: the host's animation and the camera.
  void update(double frameSeconds, rhi::Extent extent);
  [[nodiscard]] std::span<render::Drawer* const> drawers() const { return scene_.drawers(); }
  // Its models, for the graphics options (graphics_options.hpp: applyTextureFilter).
  [[nodiscard]] render::ModelRenderer& models() { return scene_.models(); }
  // How dark the screen is, from 0 to 1 (the fades in and out).
  [[nodiscard]] float fadeLevel() const { return script_.fadeLevel(); }
  // Over once it faded out; the answers and the names.
  [[nodiscard]] bool finished() const { return script_.finished(); }
  [[nodiscard]] session::NewGameChoice choice() const { return script_.choice(); }

private:
  NewGameInterview(InterviewScene scene, ui::Ui& ui, NewGameSceneRules rules,
                   std::vector<std::string> lines, game::story::SoundPort* sound);

  InterviewScene scene_;
  InterviewScript script_;
};

} // namespace dwe::app
