#include "flow/NewGameFlow.hpp"

#include <CoreLog.hpp>

#include <utility>

#include "autotest/Autotest.hpp"
#include "flow/options/NamingBox.hpp"
#include "options.hpp"
#include "tamer_look/NewGameLook.hpp"

namespace dwe::app {

NewGameFlow::NewGameFlow(const Deps& deps)
    : deps_{deps}, rules_{deps.autotest != nullptr && !deps.autotest->asksNewGameScene()
                              ? std::nullopt
                              : loadNewGameSceneRules(deps.files, deps.options.ruleset)},
      openingSound_{deps.sound, deps.files},
      look_{std::make_unique<NewGameLook>(deps.ui, deps.files)} {}

NewGameFlow::~NewGameFlow() = default;

bool NewGameFlow::pressStory(const StoryPress& press) {
  return run_.interview != nullptr && run_.interview->pressStory(press);
}

bool NewGameFlow::askNaming(const NamingAsk& ask) {
  return run_.interview != nullptr && run_.interview->askNaming(ask);
}

void NewGameFlow::press(const input::InputState& input) {
  run_.interview->tick(input);
}

bool NewGameFlow::ask(const PlayStart& start) {
  if (!rules_) {
    return false;
  }
  NewGameSceneRules sceneRules = *rules_;
  sceneRules.naming.length =
      nameLength(sceneRules.naming, deps_.settings.ui.longNames.value_or(true));
  sceneRules.naming.partnerMayStayUnnamed = deps_.settings.ui.optionalPartnerName.value_or(false);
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
  run_.interview = std::move(*made);
  run_.startAfter = start;
  deps_.screens.push(*this);
  return true;
}

std::optional<PlayStart> NewGameFlow::update(double gameSeconds, rhi::Device& device,
                                             render::ScreenFade& fade) {
  if (!run_.interview) {
    return std::nullopt;
  }
  run_.interview->update(gameSeconds, deps_.renderer.targetExtent());
  fade.setDarkness(run_.interview->fadeLevel());
  if (!run_.interview->finished()) {
    return std::nullopt;
  }
  if (look_->waiting()) {
    return std::nullopt;
  }
  PlayStart start = *std::exchange(run_.startAfter, std::nullopt);
  start.choice = run_.interview->choice();
  if (look_->picked()) {
    start.choice->look = *look_->picked();
  }
  // The scene's models leave the GPU before the game starts (main.c: unloadNewGameScene).
  device.waitIdle();
  reset();
  return start;
}

void NewGameFlow::reset() {
  deps_.screens.remove(*this);
  run_.interview.reset();
  run_.startAfter.reset();
  look_->reset();
}

} // namespace dwe::app
