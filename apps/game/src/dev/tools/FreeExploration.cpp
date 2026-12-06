#include "dev/tools/FreeExploration.hpp"

#include <CoreLog.hpp>
#include <Field.hpp>

#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <utility>
#include <variant>

#include "core/ui/Messages.hpp"

namespace dwe::app {

bool startFreeExploration(bool option, const std::optional<bool>& saved) {
  return option || saved.value_or(false);
}

FreeExploration::FreeExploration(FreeExplorationDesc desc, bool explore) : desc_{std::move(desc)} {
  desc_.scene->field().triggers().exploration().setExplore(explore);
  desc_.ui->setSetting(FreeExplorationSetting, explore);
  if (explore) {
    core::logInfo("{}", messages::FreeExplorationAtStart);
  }
}

void FreeExploration::change(const ui::UiValue& value) {
  if (const bool* explore = std::get_if<bool>(&value); explore != nullptr) {
    desc_.scene->field().triggers().exploration().setExplore(*explore);
    desc_.settings->app.freeExploration = *explore;
    if (desc_.settingsFile) {
      saveUserSettings(*desc_.settingsFile, *desc_.settings);
    }
  }
  desc_.ui->setSetting(FreeExplorationSetting,
                       desc_.scene->field().triggers().exploration().explores());
}

void FreeExploration::choose(const ui::UiValue& place) {
  if (const double* row = std::get_if<double>(&place); row != nullptr && *row >= 0.0) {
    desc_.scene->field().triggers().exploration().choose(static_cast<std::size_t>(*row));
  }
}

void FreeExploration::stay() {
  desc_.scene->field().triggers().exploration().choose(std::nullopt);
}

void FreeExploration::pressSettings(bool pressed) const {
  if (pressed && desc_.scene->field().triggers().exploration().choice()) {
    desc_.scene->field().triggers().exploration().choose(std::nullopt);
  }
}

void FreeExploration::update() const {
  const auto& choice = desc_.scene->field().triggers().exploration().choice();
  const bool shown = desc_.ui->isVisible(DestinationChoiceDocument);
  if (!choice) {
    if (shown) {
      desc_.ui->hide(DestinationChoiceDocument);
    }
    return;
  }
  if (shown) {
    return;
  }
  desc_.ui->setSetting(ExplorationPlacesSetting, static_cast<double>(choice->places.size()));
  desc_.ui->setSetting(ExplorationStorySetting,
                       choice->vanilla ? static_cast<double>(*choice->vanilla) : -1.0);
  for (std::size_t index = 0; index < choice->places.size(); ++index) {
    const std::string& map = choice->places[index].map;
    desc_.ui->setSetting(std::format("{}{}", ExplorationPlaceNamePrefix, index),
                         desc_.scene->queries().nameKeyOf(map));
    desc_.ui->setSetting(std::format("{}{}", ExplorationPlaceMapPrefix, index), map);
  }
  desc_.ui->show(DestinationChoiceDocument, true);
}

} // namespace dwe::app
