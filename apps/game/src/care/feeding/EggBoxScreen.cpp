#include "care/feeding/EggBoxScreen.hpp"

#include <CoreLog.hpp>
#include <ImageReference.hpp>
#include <ModelData.hpp>

#include <format>
#include <span>
#include <string>
#include <variant>

#include "death/death/EggIcon.hpp"
#include "death/death/EggSkin.hpp"

namespace dwe::app {

namespace {

constexpr std::string_view EggsSetting = "egg_box_eggs";
// Each egg's look, from 1: the base egg it looks like and its skin's icon, if it has one.
constexpr std::string_view ShellSetting = "egg_box_egg_{}_shell";
constexpr std::string_view IconSetting = "egg_box_egg_{}_icon";
constexpr std::string_view IconImage = "egg_box_egg_{}";

core::Result<assets::Image> skinIcon(const assets::VirtualFileSystem& files,
                                     const assets::ModelData& egg, std::string_view skin) {
  return ui::parseImageReference(skin)
      .and_then(
          [&](const ui::ImageReference& reference) { return ui::loadImage(files, reference); })
      .transform([&](const assets::Image& image) { return paintEggIconSheet(egg, image); });
}

} // namespace

EggBoxScreen::EggBoxScreen(session::GameSession& session, ui::Ui& ui,
                           const assets::VirtualFileSystem& files)
    : session_{&session}, ui_{&ui}, files_{&files} {}

bool EggBoxScreen::take(const session::StoryScreenRequest& request,
                        const session::StoryScenes& scenes) {
  if (request.screen != session::StoryScreen::EggBox) {
    return false;
  }
  sounds_.reset();
  if (const auto& death = scenes.rules().death; death.has_value()) {
    sounds_ = death->eggBox;
  }
  const std::span<const game::partner::RebirthEgg> eggs = session_->partner().lineage().eggs();
  eggs_ = eggs.size();
  chosen_.reset();
  if (eggs_ == 0 || !request.waits) {
    core::logWarning("[port:death] DOO2_openEggBox (doo2.c:721): no egg to take, the box closes");
    over_ = request.waits;
    return true;
  }
  core::logDebug("[port:death] DOO2_openEggBox (doo2.c:721): {} eggs", eggs_);
  publishLooks(eggs);
  ui_->setSetting(EggsSetting, static_cast<double>(eggs_));
  ui_->show(EggBoxDocument, true);
  open_ = true;
  playSound(sounds_.transform([](const session::StoryEggBoxRules& box) { return box.open; }));
  return true;
}

void EggBoxScreen::publishLooks(std::span<const game::partner::RebirthEgg> eggs) {
  std::optional<core::Result<assets::ModelData>> egg;
  for (std::size_t slot = 0; slot < eggs.size(); ++slot) {
    const game::partner::RebirthEgg& look = eggs[slot];
    ui_->setSetting(std::format(ShellSetting, slot + 1), static_cast<double>(look.shell));
    std::string icon;
    if (!look.skin.empty()) {
      if (!egg) {
        egg = assets::loadModelById(*files_, EggModel);
      }
      auto painted = egg->and_then(
          [&](const assets::ModelData& model) { return skinIcon(*files_, model, look.skin); });
      if (painted) {
        icon = ui_->setGeneratedImage(std::format(IconImage, slot + 1), std::move(*painted));
      } else {
        core::logWarning("egg box: no icon for {}: {}", look.id, painted.error().message);
      }
    }
    ui_->setSetting(std::format(IconSetting, slot + 1), icon);
  }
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
