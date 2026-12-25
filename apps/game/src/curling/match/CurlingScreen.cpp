#include "CurlingScreen.hpp"

#include <CoreLog.hpp>
#include <FieldFeature.hpp>
#include <InputState.hpp>

#include <utility>

namespace dwe::app {

namespace {

using game::curling::CurlingEvent;

// kar.c: KAR_tick runs once a frame of the original's 20 a second.
constexpr double CurlingFrameSeconds = 1.0 / 20.0;

} // namespace

CurlingScreen::CurlingScreen(session::CurlingAdapter& curling, session::GameSession& session,
                             ui::Ui& ui, game::story::SoundPort* sound, modules::EventBus* events)
    : curling_{&curling}, session_{&session}, sound_{sound}, stage_{curling}, hud_{ui},
      events_{events} {}

bool CurlingScreen::start(FieldFeature& scene, std::optional<CurlingCupMatch> cup) {
  if (cup) {
    if (auto begun = curling_->beginCup(*session_, cup->opponent); !begun) {
      core::logWarning("[collections] a curling cup's match: {}", begun.error().message);
      return false;
    }
  } else if (auto begun = curling_->begin(*session_); !begun) {
    core::logWarning("[port:curling] KAR_start (kar.c:778): {}; the scene ends at once",
                     begun.error().message);
    return false;
  }
  cup_ = std::move(cup);
  running_ = true;
  frameSeconds_ = 0.0;
  buttons_ = {};
  hud_.open();
  hud_.update(*curling_);
  stage_.begin(scene);
  return true;
}

void CurlingScreen::press(const input::InputState& input) {
  if (!running_) {
    return;
  }
  buttons_.up = input.isDown("move_up") || input.isDown("cross_up");
  buttons_.down = input.isDown("move_down") || input.isDown("cross_down");
  buttons_.left = input.isDown("move_left") || input.isDown("cross_left");
  buttons_.right = input.isDown("move_right") || input.isDown("cross_right");
  buttons_.upPressed =
      buttons_.upPressed || input.wasPressed("move_up") || input.wasPressed("cross_up");
  buttons_.downPressed =
      buttons_.downPressed || input.wasPressed("move_down") || input.wasPressed("cross_down");
  buttons_.leftPressed =
      buttons_.leftPressed || input.wasPressed("move_left") || input.wasPressed("cross_left");
  buttons_.rightPressed =
      buttons_.rightPressed || input.wasPressed("move_right") || input.wasPressed("cross_right");
  buttons_.confirmPressed = buttons_.confirmPressed || input.wasPressed("confirm");
}

void CurlingScreen::tick(FieldFeature& scene, double seconds) {
  if (!running_) {
    return;
  }
  frameSeconds_ += seconds;
  while (running_ && frameSeconds_ >= CurlingFrameSeconds) {
    frameSeconds_ -= CurlingFrameSeconds;
    frame(scene);
  }
}

void CurlingScreen::frame(FieldFeature& scene) {
  stage_.placeHands(scene);
  const game::curling::CurlingButtons buttons = buttons_;
  buttons_.upPressed = false;
  buttons_.downPressed = false;
  buttons_.leftPressed = false;
  buttons_.rightPressed = false;
  buttons_.confirmPressed = false;
  // The span lives until the next tick of the match.
  for (const CurlingEvent& event : curling_->play(*session_, buttons)) {
    follow(scene, event);
  }
  stage_.faceCharacters(scene);
  const game::curling::Match* match = curling_->match();
  if (match == nullptr || match->finished()) {
    end(scene);
    return;
  }
  stage_.show(scene);
  hud_.update(*curling_);
}

void CurlingScreen::follow(FieldFeature& scene, const CurlingEvent& event) {
  switch (event.kind) {
  case CurlingEvent::Kind::Sound:
    if (sound_ != nullptr) {
      sound_->playSound(event.a, event.b);
    }
    break;
  case CurlingEvent::Kind::RollingSound:
    if (sound_ != nullptr) {
      stopRolling();
      rolling_ = sound_->playHeldSound(event.a, event.b);
    }
    break;
  case CurlingEvent::Kind::SoundStop:
    stopRolling();
    break;
  default:
    stage_.apply(scene, event);
    break;
  }
}

void CurlingScreen::stopRolling() {
  if (sound_ != nullptr && rolling_) {
    sound_->stopHeldSound(*rolling_);
  }
  rolling_.reset();
}

void CurlingScreen::end(FieldFeature& scene) {
  running_ = false;
  stopRolling();
  stage_.end(scene);
  hud_.close();
  if (auto cup = std::exchange(cup_, std::nullopt)) {
    auto scores = curling_->finishCup();
    if (!scores) {
      core::logWarning("[collections] a curling cup's match: {}", scores.error().message);
    }
    if (cup->done) {
      cup->done(scores.value_or(std::array<std::int32_t, 2>{0, 0}));
    }
    return;
  }
  if (auto result = curling_->finish(); !result) {
    core::logWarning("[port:curling] KAR_finishMatch (kar.c:945): {}", result.error().message);
  }
  publishOn(events_, PartnerSceneEnded{.scene = PartnerSceneKind::Curling});
}

} // namespace dwe::app
