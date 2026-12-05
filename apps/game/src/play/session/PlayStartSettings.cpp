#include "play/session/PlayStartSettings.hpp"

#include <DebugUi.hpp>
#include <GameSession.hpp>
#include <SessionFieldFacts.hpp>
#include <SessionMapHeadLines.hpp>
#include <SessionMusic.hpp>
#include <StoryGameOrders.hpp>
#include <StoryScenes.hpp>
#include <Ui.hpp>
#include <WeatherSeed.hpp>

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>

#include "Composition.hpp"
#include "battle/screen/BattleScreen.hpp"
#include "battle_ground.hpp"
#include "boss_arrival_scene.hpp"
#include "chart_requirements.hpp"
#include "coop/trades/BulkTrades.hpp"
#include "core/settings/UserSettings.hpp"
#include "curling/match/CurlingScreen.hpp"
#include "evolution/scene/EvolutionScene.hpp"
#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"
#include "field_care.hpp"
#include "field_story_props.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "gym/training/GymScreen.hpp"
#include "hd_scenery_setting.hpp"
#include "inventory/field_items/FieldItemsScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "minimap_enemies.hpp"
#include "minimap_items.hpp"
#include "options.hpp"
#include "partner_tab.hpp"
#include "play/BattleStart.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayChoices.hpp"
#include "play/session/PlayContext.hpp"
#include "play/session/PlayHudMarks.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "play/session/PlaySettings.hpp"
#include "recruit_bar.hpp"
#include "save_indicator.hpp"
#include "session_start.hpp"
#include "shop_job/job/ShopJobRulesPanel.hpp"
#include "story/scenes/StoryFieldLink.hpp"
#include "story/text/StoryTextbox.hpp"
#include "story_map_edits.hpp"
#include "story_text_rows.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"
#include "weather_ambience.hpp"
#include "world_map_screen.hpp"

namespace dwe::app::playing {

void applyStartSettings(PlayParts& parts) {
  const PlayContext& context = parts.core.context;
  // The chibi style (chibi_style.hpp): the saved mode (external models unless chosen), or every
  // model through the detector with --chibi for a run (development). The options change it
  // through the game (game.cpp).
  const ChibiMode chibi = context.options->chibi
                              ? ChibiMode::EveryModel
                              : startChibiMode(context.userSettings->graphics.chibiStyle);
  parts.core.scene->parts().actors.actorPoses.setChibiMode(chibi);
  parts.core.context.ui->setSetting(ChibiStyleSetting, std::string{chibiModeName(chibi)});
  // Smooth motion (game::field::FieldTiming::smoothMotion), the engine's, on unless turned off.
  const bool smooth = context.userSettings->graphics.smoothMotion.value_or(true);
  parts.core.scene->field().actors().timing().smoothMotion() = smooth;
  parts.core.context.ui->setSetting(SmoothMotionSetting, smooth);
  // HD scenery (hd_scenery_setting.hpp), the engine's, on unless turned off.
  parts.core.scene->parts().look.graphics.setHdScenery(startHdScenery(*context.userSettings));
  // The time in digits under the HUD's clock, the engine's, on unless turned off.
  parts.core.context.ui->setSetting(DigitalTimeSetting,
                                    context.userSettings->hud.digitalTime.value_or(true));
  // The evolution requirements on the chart (an engine improvement), on unless turned off.
  parts.core.context.ui->setSetting(EvolutionRequirementsSetting,
                                    context.userSettings->hud.evolutionRequirements.value_or(true));
  // The signs painted in the maps, in the player's language unless turned off.
  const bool translatedSigns = context.userSettings->ui.translatedSigns.value_or(true);
  parts.core.scene->parts().maps.signs.setTranslatedSigns(translatedSigns);
  parts.core.context.ui->setSetting(TranslatedSignsSetting, translatedSigns);
  // The sprite characters drawn as their models (sprite_characters.hpp), on unless turned off.
  const bool modelCharacters = context.userSettings->graphics.modelCharacters.value_or(true);
  parts.core.scene->parts().actors.spriteStandIns.setModelCharacters(modelCharacters);
  parts.core.context.ui->setSetting(ModelCharactersSetting, modelCharacters);
  // The status page's extras (the tiredness and the care mistakes), on unless turned off.
  parts.core.context.ui->setSetting(StatusExtrasSetting,
                                    context.userSettings->hud.statusExtras.value_or(true));
  parts.core.context.ui->setSetting(EvolutionActiveSetting, false);
  // Long names in the naming box, on unless turned off.
  parts.core.context.ui->setSetting(LongNamesSetting,
                                    context.userSettings->ui.longNames.value_or(true));
  // The recruit bars (the shop job's and the stones game's), on unless turned off.
  parts.core.context.ui->setSetting(RecruitBarSetting,
                                    context.userSettings->hud.shopJobBar.value_or(true));
  // A space after the names the texts insert (story_text_rows.hpp), on unless turned off.
  parts.core.context.ui->setSetting(NameSpacingSetting,
                                    context.userSettings->ui.nameSpacing.value_or(true));
  // Continuous music across the maps that share a song, on unless turned off.
  const bool continuousMusic = context.userSettings->sound.continuousMusic.value_or(true);
  if (session::SessionMusic* music = parts.core.game.session->audio().music(); music != nullptr) {
    music->setContinuousMusic(continuousMusic);
  }
  parts.core.context.ui->setSetting(ContinuousMusicSetting, continuousMusic);
  // Several needs in the partner's bubble at once, on unless turned off.
  parts.core.context.ui->setSetting(NeedBubbleStackSetting,
                                    context.userSettings->hud.needBubbleStack.value_or(true));
  // Enemy life bars over every enemy still standing, off unless turned on.
  const bool enemyHpBars = context.userSettings->hud.enemyHpBars.value_or(false);
  parts.scenes.battleScreen.options().setEnemyHpBars(enemyHpBars);
  parts.core.context.ui->setSetting(EnemyHpBarsSetting, enemyHpBars);
  // Batch training: one session a course, the original's, unless more were chosen.
  parts.menus.gymScreen.setSessions(
      context.userSettings->tweaks.gymSessions.value_or(GymSessionsMin));
  // The play options, all off and the difficulty normal unless chosen.
  playing::applyPlayOptions(parts);
}

void startWorld(PlayParts& parts) {
  const PlayContext& context = parts.core.context;
  session::GameSession& session = *parts.core.game.session;
  // The weather, on unless turned off: the playthrough's seed from the save, a kind --weather
  // forces, and its sound.
  if (parts.core.game.systems.world.weather != nullptr) {
    parts.core.scene->parts().look.weather.setWeatherSeed(
        parts.core.game.systems.world.weather->seed());
  }
  parts.core.scene->parts().look.weather.forceWeather(context.options->weather);
  const bool weather = context.userSettings->graphics.weather.value_or(
      context.userSettings->graphics.weatherDefault);
  parts.core.scene->parts().look.weather.setWeatherEnabled(weather);
  parts.core.context.ui->setSetting(WeatherSetting, weather);
  // The seasons, on unless turned off, and a season --season forces.
  parts.core.scene->parts().look.seasons.forceSeason(context.options->season);
  const bool seasons =
      context.userSettings->graphics.seasons.value_or(true) && !context.options->seasonsOff;
  parts.core.scene->parts().look.seasons.setSeasonsEnabled(seasons);
  parts.core.context.ui->setSetting(SeasonsSetting, seasons);
  parts.venues.weatherAmbience = std::make_unique<WeatherAmbience>(context.sound, *context.files);
  // The island map on M, on unless turned off.
  parts.core.context.ui->setSetting(WorldMapSetting,
                                    context.userSettings->hud.worldMap.value_or(true));
  // The enemies on the minimap, on unless turned off.
  parts.hud.minimapEnemiesShown = context.userSettings->hud.minimapEnemies.value_or(true);
  parts.core.context.ui->setSetting(MinimapEnemiesSetting, parts.hud.minimapEnemiesShown);
  if (context.files != nullptr) {
    StoryFightMarks storyFights;
    if (parts.core.game.systems.world.scenes != nullptr) {
      const game::story::StoryBattleRules& battle =
          parts.core.game.systems.world.scenes->rules().battle;
      storyFights = {.fixedFightTrigger = battle.fixedFightTrigger,
                     .predefinedVariable = battle.predefinedVariable};
    }
    parts.hud.minimapEnemies.emplace(*context.files, storyFights);
    // The shops' and services' lines, read as the game loads rather than on the first visit's
    // frame (#221); they keep what this read (GameSystems::mapHeadLines).
    std::ignore =
        session::readMapHeadLineTables(*context.files, parts.core.game.systems.mapHeadLines.get());
  }
  // The items on the ground on the minimap, on unless turned off.
  parts.hud.minimapItemsShown = context.userSettings->hud.minimapItems.value_or(true);
  parts.core.context.ui->setSetting(MinimapItemsSetting, parts.hud.minimapItemsShown);
  // The canonical stages on the chart, off unless turned on.
  parts.core.context.ui->setSetting(CanonicalStagesSetting,
                                    context.userSettings->hud.canonicalStages.value_or(false));
  // The rare items, off unless turned on.
  const bool rareItems = playing::playSettings(parts).rules.rareItems.value_or(false);
  parts.core.game.systems.raising.fieldItems->rare().setEnabled(rareItems);
  parts.core.context.ui->setSetting(RareItemsSetting, rareItems);
  // The save indicator's document goes up before the HUD's, which takes the focus.
  parts.notices.saveIndicator.emplace(*parts.core.context.ui,
                                      parts.core.game.session->saves().savesWritten(),
                                      context.userSettings->hud.saveNotice.value_or(true));
  parts.notices.evolutionNotice.emplace(*parts.core.context.ui);
  // The autosave, on unless turned off.
  const bool autosave = context.userSettings->rules.autosave.value_or(true);
  parts.core.game.session->autosave().setAutosaveEnabled(autosave);
  parts.core.context.ui->setSetting(AutosaveSetting, autosave);
  parts.venues.bulkTrades.start();
  parts.core.context.ui->show("hud");
  parts.field.fieldNumbers.emplace(*parts.core.context.ui,
                                   parts.core.scene->field().rules().transition.frameSeconds);
  // The tuning panel tunes the game's ruleset, sets the speed of its clock, pauses it and jumps it.
  // It is attached last and detached first, so it never points at a game half built or half gone.
  parts.core.context.debugUi->tuning().attach({.files = parts.core.context.files,
                                               .store = &session.rules().store(),
                                               .clock = &session.clock()});
  parts.core.context.debugUi->tuning().addTab(partnerTab(session));
}

} // namespace dwe::app::playing
