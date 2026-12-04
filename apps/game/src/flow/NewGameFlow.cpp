#include "flow/NewGameFlow.hpp"

#include <dwe/core/log.hpp>

#include <utility>

#include "autotest/Autotest.hpp"
#include "flow/options/NamingBox.hpp"
#include "options.hpp"

namespace dwe::app {

NewGameFlow::NewGameFlow(const Deps& deps)
    : deps_{deps}, rules_{deps.autotest != nullptr && !deps.autotest->asksNewGameScene()
                              ? std::nullopt
                              : loadNewGameSceneRules(deps.files, deps.options.ruleset)},
      openingSound_{deps.sound, deps.files} {}

NewGameFlow::~NewGameFlow() = default;

bool NewGameFlow::pressStory(const StoryPress& press) {
  return interview_ != nullptr && interview_->pressStory(press);
}

bool NewGameFlow::askNaming(const NamingAsk& ask) {
  return interview_ != nullptr && interview_->askNaming(ask);
}

void NewGameFlow::press(const input::InputState& input) {
  interview_->tick(input);
}

bool NewGameFlow::ask(const PlayStart& start) {
  if (!rules_) {
    return false;
  }
  NewGameSceneRules sceneRules = *rules_;
  sceneRules.naming.length =
      nameLength(sceneRules.naming, deps_.settings.ui.longNames.value_or(true));
  auto made = NewGameInterview::create(deps_.renderer, deps_.ui, deps_.files, std::move(sceneRules),
                                       &openingSound_, [this](render::ModelRenderer& models) {
                                         prepareModels(models, deps_.graphics.options(),
                                                       deps_.upscaleCache);
                                       });
  if (!made) {
    core::logWarning("new game scene: {}; the game starts without the questions",
                     made.error().message);
    return false;
  }
  core::logDebug("[port:story] newGameScene (main.c:3727): the opening's questions");
  interview_ = std::move(*made);
  startAfter_ = start;
  deps_.screens.push(*this);
  return true;
}

std::optional<PlayStart> NewGameFlow::update(double gameSeconds, rhi::Device& device,
                                             render::ScreenFade& fade) {
  if (!interview_) {
    return std::nullopt;
  }
  interview_->update(gameSeconds, deps_.renderer.targetExtent());
  fade.setDarkness(interview_->fadeLevel());
  if (!interview_->finished()) {
    return std::nullopt;
  }
  PlayStart start = *std::exchange(startAfter_, std::nullopt);
  start.choice = interview_->choice();
  // The scene's models leave the GPU before the game starts (main.c: unloadNewGameScene).
  device.waitIdle();
  reset();
  return start;
}

void NewGameFlow::reset() {
  deps_.screens.remove(*this);
  interview_.reset();
  startAfter_.reset();
}

} // namespace dwe::app
