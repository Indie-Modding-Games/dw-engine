#include "play/session/PlaySettingRoutes.hpp"

#include <dwe/session/session_music.hpp>
#include <dwe/ui/ui.hpp>

#include <memory>
#include <optional>
#include <string_view>
#include <variant>
#include <vector>

#include "Composition.hpp"
#include "battle/screen/BattleScreen.hpp"
#include "battle_ground.hpp"
#include "boss_arrival_scene.hpp"
#include "chart_requirements.hpp"
#include "coop/trades/BulkTrades.hpp"
#include "core/settings/OptionContext.hpp"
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

bool PlaySettingRoutes::apply(const ui::UiCommand& command) {
  return runRoute(*this, routes(), command);
}

const std::vector<PlaySettingRoutes::Route>& PlaySettingRoutes::routes() {
  using contract::OptionId;
  using S = PlaySettingRoutes;
  static const std::vector<Route> table{
      {OptionId::SmoothMotion, &S::smoothMotion},
      {OptionId::WorldMap, &S::shownFlag<OptionId::WorldMap, &UserSettings::worldMap>},
      {OptionId::MinimapEnemies, &S::minimapEnemies},
      {OptionId::MinimapItems, &S::minimapItems},
      {OptionId::QuickBattleStart, &S::playOption<OptionId::QuickBattleStart>},
      {OptionId::SkipEvolution, &S::playOption<OptionId::SkipEvolution>},
      {OptionId::HoldToCancelEvolution, &S::playOption<OptionId::HoldToCancelEvolution>},
      {OptionId::EvolutionTimerInfo, &S::playOption<OptionId::EvolutionTimerInfo>},
      {OptionId::ChooseEggAfterLivesLost, &S::playOption<OptionId::ChooseEggAfterLivesLost>},
      {OptionId::RandomEligibleEvolution, &S::playOption<OptionId::RandomEligibleEvolution>},
      {OptionId::GenerousTalk, &S::playOption<OptionId::GenerousTalk>},
      {OptionId::ExtraToilets, &S::playOption<OptionId::ExtraToilets>},
      {OptionId::PoopCleanup, &S::playOption<OptionId::PoopCleanup>},
      {OptionId::AngemonEventZone, &S::playOption<OptionId::AngemonEventZone>},
      {OptionId::WhamonInWater, &S::playOption<OptionId::WhamonInWater>},
      {OptionId::BoostedTechniques, &S::playOption<OptionId::BoostedTechniques>},
      {OptionId::EnemyHpBars, &S::enemyHpBars},
      {OptionId::NeedBubbleStack,
       &S::shownFlag<OptionId::NeedBubbleStack, &UserSettings::needBubbleStack>},
      {OptionId::ShopJobBar, &S::shownFlag<OptionId::ShopJobBar, &UserSettings::shopJobBar>},
      {OptionId::NameSpacing, &S::shownFlag<OptionId::NameSpacing, &UserSettings::nameSpacing>},
      {OptionId::ContinuousMusic, &S::continuousMusic},
      {OptionId::DigitalTime, &S::shownFlag<OptionId::DigitalTime, &UserSettings::digitalTime>},
      {OptionId::BulkTrades, &S::bulkTrades},
      {OptionId::EvolutionRequirements,
       &S::shownFlag<OptionId::EvolutionRequirements, &UserSettings::evolutionRequirements>},
      {OptionId::CanonicalStages,
       &S::shownFlag<OptionId::CanonicalStages, &UserSettings::canonicalStages>},
      {OptionId::RareItems, &S::rareItems},
      {OptionId::LongNames, &S::longNames},
      {OptionId::StatusExtras, &S::shownFlag<OptionId::StatusExtras, &UserSettings::statusExtras>},
      {OptionId::ModelCharacters, &S::modelCharacters},
      {OptionId::TranslatedSigns, &S::translatedSigns},
      {OptionId::Autosave, &S::autosave},
      {OptionId::SaveNotice, &S::saveNotice},
  };
  return table;
}

void PlaySettingRoutes::keep(std::optional<bool> UserSettings::* saved, bool on) {
  const PlayContext& context = parts_.core.context;
  context.userSettings->*saved = on;
  if (context.settingsFile) {
    saveUserSettings(*context.settingsFile, *context.userSettings);
  }
}

template <contract::OptionId Option, std::optional<bool> UserSettings::* Saved>
void PlaySettingRoutes::shownFlag(const ui::UiValue& value) {
  if (const bool* on = std::get_if<bool>(&value)) {
    parts_.core.context.ui->setSetting(contract::optionName(Option), *on);
    keep(Saved, *on);
  }
}

void PlaySettingRoutes::smoothMotion(const ui::UiValue& value) {
  game::field::Field& field = parts_.core.scene->field();
  if (const bool* smooth = std::get_if<bool>(&value)) {
    field.setSmoothMotion(*smooth);
    keep(&UserSettings::smoothMotion, *smooth);
  }
  parts_.core.context.ui->setSetting(SmoothMotionSetting, field.smoothMotion());
}

void PlaySettingRoutes::minimapEnemies(const ui::UiValue& value) {
  if (const bool* shown = std::get_if<bool>(&value)) {
    parts_.hud.minimapEnemiesShown = *shown;
    shownFlag<contract::OptionId::MinimapEnemies, &UserSettings::minimapEnemies>(value);
  }
}

void PlaySettingRoutes::minimapItems(const ui::UiValue& value) {
  if (const bool* shown = std::get_if<bool>(&value)) {
    parts_.hud.minimapItemsShown = *shown;
    shownFlag<contract::OptionId::MinimapItems, &UserSettings::minimapItems>(value);
  }
}

void PlaySettingRoutes::enemyHpBars(const ui::UiValue& value) {
  if (const bool* shown = std::get_if<bool>(&value)) {
    parts_.scenes.battleScreen.options().setEnemyHpBars(*shown);
    shownFlag<contract::OptionId::EnemyHpBars, &UserSettings::enemyHpBars>(value);
  }
}

void PlaySettingRoutes::continuousMusic(const ui::UiValue& value) {
  if (const bool* continuous = std::get_if<bool>(&value)) {
    if (session::SessionMusic* music = parts_.core.game.session->music(); music != nullptr) {
      music->setContinuousMusic(*continuous);
    }
    shownFlag<contract::OptionId::ContinuousMusic, &UserSettings::continuousMusic>(value);
  }
}

void PlaySettingRoutes::bulkTrades(const ui::UiValue& value) {
  if (const bool* bulk = std::get_if<bool>(&value)) {
    parts_.venues.bulkTrades.change(*bulk);
  }
}

void PlaySettingRoutes::rareItems(const ui::UiValue& value) {
  if (const bool* rare = std::get_if<bool>(&value)) {
    parts_.core.game.systems.fieldItems->setRareItems(*rare);
    shownFlag<contract::OptionId::RareItems, &UserSettings::rareItems>(value);
  }
}

void PlaySettingRoutes::longNames(const ui::UiValue& value) {
  if (const bool* longNames = std::get_if<bool>(&value)) {
    if (parts_.scenes.namingBox != nullptr) {
      parts_.scenes.namingBox->setLongNames(*longNames);
    }
    shownFlag<contract::OptionId::LongNames, &UserSettings::longNames>(value);
  }
}

void PlaySettingRoutes::modelCharacters(const ui::UiValue& value) {
  if (const bool* on = std::get_if<bool>(&value)) {
    parts_.core.scene->parts().actors.spriteStandIns.setModelCharacters(*on);
    shownFlag<contract::OptionId::ModelCharacters, &UserSettings::modelCharacters>(value);
  }
}

void PlaySettingRoutes::translatedSigns(const ui::UiValue& value) {
  if (const bool* translated = std::get_if<bool>(&value)) {
    parts_.core.scene->parts().maps.signs.setTranslatedSigns(*translated);
    shownFlag<contract::OptionId::TranslatedSigns, &UserSettings::translatedSigns>(value);
  }
}

void PlaySettingRoutes::autosave(const ui::UiValue& value) {
  const PlayContext& context = parts_.core.context;
  if (const auto autosave =
          changeAutosave(value, *context.ui, *context.userSettings, context.settingsFile)) {
    parts_.core.game.session->setAutosaveEnabled(*autosave);
  }
}

void PlaySettingRoutes::saveNotice(const ui::UiValue& value) {
  if (const bool* notice = std::get_if<bool>(&value)) {
    parts_.notices.saveIndicator->setEnabled(*notice);
    keep(&UserSettings::saveNotice, *notice);
  }
}

} // namespace dwe::app
