#include "care/feeding/EggBoxScreen.hpp"

#include <CoreLog.hpp>

#include <variant>

namespace dwe::app {

namespace {

constexpr std::string_view EggsSetting = "egg_box_eggs";

} // namespace

EggBoxScreen::EggBoxScreen(session::GameSession& session, ui::Ui& ui)
    : session_{&session}, ui_{&ui} {}

bool EggBoxScreen::take(const session::StoryScreenRequest& request,
                        const session::StoryScenes& scenes) {
  if (request.screen != session::StoryScreen::EggBox) {
    return false;
  }
  sounds_.reset();
  if (const auto& death = scenes.rules().death; death.has_value()) {
    sounds_ = death->eggBox;
  }
  eggs_ = session_->rules().partnerRules().life.rebirth.babies.size();
  chosen_.reset();
  if (eggs_ == 0 || !request.waits) {
    core::logWarning("[port:death] DOO2_openEggBox (doo2.c:721): no egg to take, the box closes");
    over_ = request.waits;
    return true;
  }
  core::logDebug("[port:death] DOO2_openEggBox (doo2.c:721): {} eggs", eggs_);
  ui_->setSetting(EggsSetting, static_cast<double>(eggs_));
  ui_->show(EggBoxDocument, true);
  open_ = true;
  playSound(sounds_.transform([](const session::StoryEggBoxRules& box) { return box.open; }));
  return true;
}

void EggBoxScreen::closed() {
  // DOO2_tickEggInput ends once the box has shrunk away (UI_BOX_DATA[3].state 0).
  if (chosen_.has_value()) {
    ui_->hide(EggBoxDocument);
    open_ = false;
    over_ = true;
  }
}

void EggBoxScreen::move() {
  playSound(sounds_.transform([](const session::StoryEggBoxRules& box) { return box.move; }));
}

void EggBoxScreen::choose(const ui::UiValue& egg) {
  const double* number = std::get_if<double>(&egg);
  if (number == nullptr || *number < 0.0 || static_cast<std::size_t>(*number) >= eggs_) {
    core::logWarning("[port:death] DOO2_tickEggInput (doo2.c:739): no such egg");
    return;
  }
  if (chosen_.has_value()) {
    return;
  }
  // DOO2_tickEggInput: the egg is taken with its sound and the box shrinks (removeAnimatedUIBox);
  // the story goes on once the document says the box is gone.
  chosen_ = static_cast<std::size_t>(*number);
  playSound(sounds_.transform([](const session::StoryEggBoxRules& box) { return box.choose; }));
}

void EggBoxScreen::update(session::StoryScenes& scenes) {
  if (!over_) {
    return;
  }
  over_ = false;
  if (chosen_.has_value()) {
    scenes.requests().chooseEgg(*chosen_);
  }
  chosen_.reset();
  scenes.screenClosed();
}

void EggBoxScreen::playSound(const std::optional<session::StorySceneSound>& sound) const {
  game::story::SoundPort* port = session_->audio().sound();
  if (port != nullptr && sound.has_value()) {
    port->playSound(sound->slot, sound->sound);
  }
}

} // namespace dwe::app
