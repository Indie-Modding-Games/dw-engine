#pragma once

#include <FeatureScreen.hpp>
#include <ScreenFade.hpp>
#include <ScreenStack.hpp>
#include <SessionSound.hpp>

#include <memory>
#include <optional>

#include "app_flow.hpp"
#include "commands/SharedCommandTargets.hpp"
#include "core/display/GraphicsChanger.hpp"
#include "core/settings/UserSettings.hpp"
#include "flow/new_game/NewGameInterview.hpp"
#include "new_game_scene_rules.hpp"

namespace dwe::app {

class Autotest;
class NewGameLook;
struct Options;

// A new game asks the opening's questions first (main.c: main: newGameScene); none in an autotest,
// as the movies, unless its route asks for them. While they are asked the interview is the screen
// on top: it takes the tick and nothing else runs.
class NewGameFlow final : public modules::FeatureScreen, public StoryTarget {
public:
  struct Deps {
    render::Renderer& renderer;
    ui::Ui& ui;
    audio::Audio& sound;
    const assets::VirtualFileSystem& files;
    const Options& options;
    const UserSettings& settings;
    const GraphicsChanger& graphics;
    std::shared_ptr<const render::UpscaleCache> upscaleCache;
    modules::ScreenStack& screens;
    const Autotest* autotest;
  };

  explicit NewGameFlow(const Deps& deps);
  ~NewGameFlow() override;
  NewGameFlow(const NewGameFlow&) = delete;
  NewGameFlow& operator=(const NewGameFlow&) = delete;
  NewGameFlow(NewGameFlow&&) = delete;
  NewGameFlow& operator=(NewGameFlow&&) = delete;

  [[nodiscard]] std::string_view name() const override { return "new_game_interview"; }
  void press(const input::InputState& input) override;
  // The opening's questions and naming box (StoryOrder::Interview).
  bool pressStory(const StoryPress& press) override;
  bool askNaming(const NamingAsk& ask) override;

  // Starts the questions before `start`; false when there are none (the game begins at once).
  [[nodiscard]] bool ask(const PlayStart& start);
  [[nodiscard]] NewGameInterview* interview() const { return run_.interview.get(); }
  // Advances the questions; the game to begin once they are answered.
  [[nodiscard]] std::optional<PlayStart> update(double gameSeconds, rhi::Device& device,
                                                render::ScreenFade& fade);
  void reset();
  // The look picked after the questions (tamer_look/NewGameLook.hpp).
  [[nodiscard]] NewGameLook& look() { return *look_; }

private:
  Deps deps_;
  std::optional<NewGameSceneRules> rules_;
  session::SessionSound openingSound_;
  struct Run {
    std::unique_ptr<NewGameInterview> interview;
    std::optional<PlayStart> startAfter;
  } run_;
  std::unique_ptr<NewGameLook> look_;
};

} // namespace dwe::app
