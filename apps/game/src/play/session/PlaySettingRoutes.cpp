#include "play/session/PlaySettingRoutes.hpp"

#include <SessionMusic.hpp>
#include <Ui.hpp>

#include <memory>
#include <optional>
#include <string_view>
#include <variant>

#include "Composition.hpp"
#include "SessionFeatures.hpp"
#include "battle/screen/BattleScreen.hpp"
#include "battle_ground.hpp"
#include "boss_arrival_scene.hpp"
#include "chart_requirements.hpp"
#include "coop/trades/BulkTrades.hpp"
#include "core/settings/UserSettings.hpp"
#include "curling/match/CurlingScreen.hpp"
#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"
#include "field_care.hpp"
#include "field_story_props.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "flow/options/NamingBox.hpp"
#include "inventory/field_items/FieldItemsScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayChoices.hpp"
#include "play/session/PlayContext.hpp"
#include "play/session/PlayHudMarks.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "play/session/PlaySettings.hpp"
#include "save_indicator.hpp"
#include "session_start.hpp"
#include "story/scenes/StoryFieldLink.hpp"
#include "story/text/StoryTextbox.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"
#include "world_map_screen.hpp"

namespace dwe::app {

core::Result<void> PlaySettingRoutes::addTo(SessionFeatures& session) {
  return session.addOptions(*this);
}

void PlaySettingRoutes::keep(SettingMember<bool> saved, bool on) {
  const PlayContext& context = parts_.core.context;
  settingIn(*context.userSettings, saved) = on;
  if (context.settingsFile) {
    saveUserSettings(*context.settingsFile, *context.userSettings);
  }
}

template <contract::OptionId Option, auto Saved>
void PlaySettingRoutes::shownFlag(const ui::UiValue& value) {
  if (const bool* on = std::get_if<bool>(&value)) {
    parts_.core.context.ui->setSetting(contract::optionName(Option), *on);
    keep(Saved, *on);
  }
}

void PlaySettingRoutes::freeExploration(const ui::UiValue& value) {
  parts_.scenes.freeExploration.change(value);
}

void PlaySettingRoutes::smoothMotion(const ui::UiValue& value) {
  game::field::Field& field = parts_.core.scene->field();
  if (const bool* smooth = std::get_if<bool>(&value)) {
    field.actors().timing().smoothMotion() = *smooth;
    keep(&GraphicsSettings::smoothMotion, *smooth);
  }
  parts_.core.context.ui->setSetting(SmoothMotionSetting, field.actors().timing().smoothMotion());
}

void PlaySettingRoutes::minimapEnemies(const ui::UiValue& value) {
  if (const bool* shown = std::get_if<bool>(&value)) {
    parts_.hud.minimapEnemiesShown = *shown;
    shownFlag<contract::OptionId::MinimapEnemies, &HudSettings::minimapEnemies>(value);
  }
}

void PlaySettingRoutes::minimapItems(const ui::UiValue& value) {
  if (const bool* shown = std::get_if<bool>(&value)) {
    parts_.hud.minimapItemsShown = *shown;
    shownFlag<contract::OptionId::MinimapItems, &HudSettings::minimapItems>(value);
  }
}

void PlaySettingRoutes::enemyHpBars(const ui::UiValue& value) {
  if (const bool* shown = std::get_if<bool>(&value)) {
    parts_.scenes.battleScreen.options().setEnemyHpBars(*shown);
    shownFlag<contract::OptionId::EnemyHpBars, &HudSettings::enemyHpBars>(value);
  }
}

void PlaySettingRoutes::continuousMusic(const ui::UiValue& value) {
  if (const bool* continuous = std::get_if<bool>(&value)) {
    if (session::SessionMusic* music = parts_.core.game.session->audio().music();
        music != nullptr) {
      music->setContinuousMusic(*continuous);
    }
    shownFlag<contract::OptionId::ContinuousMusic, &SoundSettings::continuousMusic>(value);
  }
}

void PlaySettingRoutes::bulkTrades(const ui::UiValue& value) {
  if (const bool* bulk = std::get_if<bool>(&value)) {
    parts_.venues.bulkTrades.change(*bulk);
  }
}

void PlaySettingRoutes::rareItems(const ui::UiValue& value) {
  if (const bool* rare = std::get_if<bool>(&value)) {
    parts_.core.game.systems.raising.fieldItems->rare().setEnabled(*rare);
    shownFlag<contract::OptionId::RareItems, &RuleSettings::rareItems>(value);
  }
}

void PlaySettingRoutes::longNames(const ui::UiValue& value) {
  if (const bool* longNames = std::get_if<bool>(&value)) {
    if (parts_.scenes.namingBox != nullptr) {
      parts_.scenes.namingBox->setLongNames(*longNames);
    }
    shownFlag<contract::OptionId::LongNames, &UiSettings::longNames>(value);
  }
}

void PlaySettingRoutes::modelCharacters(const ui::UiValue& value) {
  if (const bool* on = std::get_if<bool>(&value)) {
    parts_.core.scene->parts().actors.spriteStandIns.setModelCharacters(*on);
    shownFlag<contract::OptionId::ModelCharacters, &GraphicsSettings::modelCharacters>(value);
  }
}

void PlaySettingRoutes::translatedSigns(const ui::UiValue& value) {
  if (const bool* translated = std::get_if<bool>(&value)) {
    parts_.core.scene->parts().maps.signs.setTranslatedSigns(*translated);
    shownFlag<contract::OptionId::TranslatedSigns, &UiSettings::translatedSigns>(value);
  }
}

void PlaySettingRoutes::saveNotice(const ui::UiValue& value) {
  if (const bool* notice = std::get_if<bool>(&value)) {
    parts_.notices.saveIndicator->setEnabled(*notice);
    keep(&HudSettings::saveNotice, *notice);
  }
}

} // namespace dwe::app
