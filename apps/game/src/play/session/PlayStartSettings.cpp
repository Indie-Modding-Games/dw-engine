#include "play/session/PlayStartSettings.hpp"

#include <DebugUi.hpp>
#include <FieldFeature.hpp>
#include <FieldParts.hpp>
#include <GameSession.hpp>
#include <SessionFieldFacts.hpp>
#include <SessionMapHeadLines.hpp>
#include <SessionMusic.hpp>
#include <ShopJobRulesPanel.hpp>
#include <StoryFacings.hpp>
#include <StoryGameOrders.hpp>
#include <StoryScenes.hpp>
#include <Ui.hpp>
#include <WeatherSeed.hpp>
#include <WorldWeather.hpp>

#include <cstddef>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <tuple>

#include "Composition.hpp"
#include "ambience/NatureAmbience.hpp"
#include "battle/screen/BattleScreen.hpp"
#include "battle_ground.hpp"
#include "boss_arrival_scene.hpp"
#include "chart_requirements.hpp"
#include "coop/trades/BulkTrades.hpp"
#include "core/settings/MapLayersOptions.hpp"
#include "core/settings/UserSettings.hpp"
#include "curling/match/CurlingScreen.hpp"
#include "evolution/scene/EvolutionScene.hpp"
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
#include "play/session/PlayHudMarks.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "play/session/PlaySettings.hpp"
#include "recruit_bar.hpp"
#include "save_indicator.hpp"
#include "session_start.hpp"
#include "story/scenes/StoryFieldLink.hpp"
#include "story/text/StoryTextbox.hpp"
#include "story_map_edits.hpp"
#include "story_text_rows.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"
#include "weather_ambience.hpp"
#include "world_map_screen.hpp"

namespace dwe::app::playing {

void applyStartSettings(PlayParts& parts) {
  PlayCore& core = parts.core;
  // The chibi style (chibi_style.hpp): the saved mode (external models unless chosen), or every
  // model through the detector with --chibi for a run (development). The options change it
  // through the game (game.cpp).
  const ChibiMode chibi = core.options.chibi
                              ? ChibiMode::EveryModel
                              : startChibiMode(core.userSettings.graphics.chibiStyle);
  parts.core.scene->parts().actors.actorPoses.setChibiMode(chibi);
  parts.core.ui.setSetting(ChibiStyleSetting, std::string{chibiModeName(chibi)});
  // Smooth motion (game::field::FieldTiming::smoothMotion), the engine's, on unless turned off.
  const bool smooth = core.userSettings.graphics.smoothMotion.value_or(true);
  parts.core.scene->field().actors().timing().smoothMotion() = smooth;
  parts.core.ui.setSetting(SmoothMotionSetting, smooth);
  // HD scenery (hd_scenery_setting.hpp), the engine's, on unless turned off.
  parts.core.scene->parts().look.graphics.setHdScenery(startHdScenery(core.userSettings));
  parts.core.scene->parts().look.graphics.setMapLayers(mapLayersLook(core.userSettings.maps));
  parts.core.scene->parts().look.graphics.setMapSwitches([&core](std::int32_t trigger) {
    const auto& story = core.game.systems.world.story;
    return story != nullptr && story->state().trigger(trigger).value_or(false);
  });
  render::MapFacings& facings = parts.core.scene->parts().look.graphics.mapFacings();
  facings.setSource([&core](std::string_view name) -> std::optional<double> {
    const auto& story = core.game.systems.world.story;
    return story != nullptr ? session::facingOf(*story, name,
                                                ruleset::elapsedMinutes(core.game.session->clock()))
                            : std::nullopt;
  });
  if (const auto& story = core.game.systems.world.story) {
    story->facings().setShown([&facings](std::string_view name) { return facings.shown(name); });
  }
  // The time in digits under the HUD's clock, the engine's, on unless turned off.
  parts.core.ui.setSetting(DigitalTimeSetting, core.userSettings.hud.digitalTime.value_or(true));
  // The evolution requirements on the chart (an engine improvement), on unless turned off.
  parts.core.ui.setSetting(EvolutionRequirementsSetting,
                           core.userSettings.hud.evolutionRequirements.value_or(true));
  // The signs painted in the maps, in the player's language unless turned off.
  const bool translatedSigns = core.userSettings.ui.translatedSigns.value_or(true);
  parts.core.scene->parts().maps.signs.setTranslatedSigns(translatedSigns);
  parts.core.ui.setSetting(TranslatedSignsSetting, translatedSigns);
  // The sprite characters drawn as their models (sprite_characters.hpp), on unless turned off.
  const bool modelCharacters = core.userSettings.graphics.modelCharacters.value_or(true);
  parts.core.scene->parts().actors.spriteStandIns.setModelCharacters(modelCharacters);
  parts.core.ui.setSetting(ModelCharactersSetting, modelCharacters);
  // The status page's extras (the tiredness and the care mistakes), on unless turned off.
  parts.core.ui.setSetting(StatusExtrasSetting, core.userSettings.hud.statusExtras.value_or(true));
  parts.core.ui.setSetting(EvolutionActiveSetting, false);
  // Long names in the naming box, on unless turned off.
  parts.core.ui.setSetting(LongNamesSetting, core.userSettings.ui.longNames.value_or(true));
  parts.core.ui.setSetting(OptionalPartnerNameSetting,
                           core.userSettings.ui.optionalPartnerName.value_or(true));
  // The recruit bars (the shop job's and the stones game's), on unless turned off.
  parts.core.ui.setSetting(RecruitBarSetting, core.userSettings.hud.shopJobBar.value_or(true));
  // A space after the names the texts insert (story_text_rows.hpp), on unless turned off.
  parts.core.ui.setSetting(NameSpacingSetting, core.userSettings.ui.nameSpacing.value_or(true));
  // Continuous music across the maps that share a song, on unless turned off.
  const bool continuousMusic = core.userSettings.sound.continuousMusic.value_or(true);
  if (session::SessionMusic* music = parts.core.game.session->audio().music(); music != nullptr) {
    music->setContinuousMusic(continuousMusic);
  }
  parts.core.ui.setSetting(ContinuousMusicSetting, continuousMusic);
  // Several needs in the partner's bubble at once, on unless turned off.
  parts.core.ui.setSetting(NeedBubbleStackSetting,
                           core.userSettings.hud.needBubbleStack.value_or(true));
  // Enemy life bars over every enemy still standing, off unless turned on.
  const bool enemyHpBars = core.userSettings.hud.enemyHpBars.value_or(false);
  parts.scenes.battleScreen.options().setEnemyHpBars(enemyHpBars);
  parts.core.ui.setSetting(EnemyHpBarsSetting, enemyHpBars);
  // Batch training: one session a course, the original's, unless more were chosen.
  parts.menus.gymScreen.batch().batch().setSessions(
      core.userSettings.tweaks.gymSessions.value_or(GymSessionsMin));
  // The play options, all off and the difficulty normal unless chosen.
  playing::applyPlayOptions(parts);
}

void startWorld(PlayParts& parts) {
  PlayCore& core = parts.core;
  session::GameSession& session = *parts.core.game.session;
  // The weather, on unless turned off: the playthrough's seed from the save, a kind --weather
  // forces, and its sound.
  if (parts.core.game.systems.world.weather != nullptr) {
    parts.core.scene->parts().look.weather.setWeatherSeed(
        parts.core.game.systems.world.weather->seed());
  }
  parts.core.scene->parts().look.weather.forceWeather(core.options.weather);
  if (parts.core.game.systems.world.climate != nullptr) {
    parts.core.game.systems.world.climate->forceKind(core.options.weather);
  }
  if (!core.options.customWeather.empty()) {
    FieldLook& look = parts.core.scene->parts().look;
    forceCustomWeather(look.weather, look.weatherState, core.options.customWeather);
  }
  const bool weather =
      core.userSettings.graphics.weather.value_or(core.userSettings.graphics.weatherDefault);
  parts.core.scene->parts().look.weather.setWeatherEnabled(weather);
  parts.core.ui.setSetting(WeatherSetting, weather);
  // The seasons, on unless turned off, and a season --season forces.
  parts.core.scene->parts().look.seasons.forceSeason(core.options.season);
  const bool seasons =
      core.userSettings.graphics.seasons.value_or(true) && !core.options.seasonsOff;
  parts.core.scene->parts().look.seasons.setSeasonsEnabled(seasons);
  parts.core.ui.setSetting(SeasonsSetting, seasons);
  parts.venues.weatherAmbience = std::make_unique<WeatherAmbience>(core.sound, core.files);
  // Its dice are its own: it never draws from the game's.
  parts.venues.natureAmbience = std::make_unique<NatureAmbience>(
      core.sound, core.files, std::random_device{}(), core.options.audioCapture.has_value());
  parts.venues.natureAmbience->setIslandMaps(
      playing::playSettings(parts).ui.islandNature.value_or(true));
  // The island map on M, on unless turned off.
  parts.core.ui.setSetting(WorldMapSetting, core.userSettings.hud.worldMap.value_or(true));
  // The enemies on the minimap, on unless turned off.
  parts.hud.minimapEnemiesShown = core.userSettings.hud.minimapEnemies.value_or(true);
  parts.core.ui.setSetting(MinimapEnemiesSetting, parts.hud.minimapEnemiesShown);
  StoryFightMarks storyFights;
  if (parts.core.game.systems.world.scenes != nullptr) {
    const game::story::StoryBattleRules& battle =
        parts.core.game.systems.world.scenes->rules().battle;
    storyFights = {.fixedFightTrigger = battle.fixedFightTrigger,
                   .predefinedVariable = battle.predefinedVariable};
  }
  parts.hud.minimapEnemies.emplace(core.files, storyFights);
  // The shops' and services' lines, read as the game loads rather than on the first visit's
  // frame (#221); they keep what this read (GameSystems::mapHeadLines).
  std::ignore =
      session::readMapHeadLineTables(core.files, parts.core.game.systems.mapHeadLines.get());
  // The items on the ground on the minimap, on unless turned off.
  parts.hud.minimapItemsShown = core.userSettings.hud.minimapItems.value_or(true);
  parts.core.ui.setSetting(MinimapItemsSetting, parts.hud.minimapItemsShown);
  // The canonical stages on the chart, off unless turned on.
  parts.core.ui.setSetting(CanonicalStagesSetting,
                           core.userSettings.hud.canonicalStages.value_or(false));
  // The rare items, off unless turned on.
  const bool rareItems = playing::playSettings(parts).rules.rareItems.value_or(false);
  parts.core.game.systems.raising.fieldItems->rare().setEnabled(rareItems);
  parts.core.ui.setSetting(RareItemsSetting, rareItems);
  // The save indicator's document goes up before the HUD's, which takes the focus.
  parts.notices.saveIndicator.emplace(parts.core.ui,
                                      parts.core.game.session->saves().savesWritten(),
                                      core.userSettings.hud.saveNotice.value_or(true));
  parts.notices.evolutionNotice.emplace(parts.core.ui);
  // The autosave, on unless turned off.
  const bool autosave = core.userSettings.rules.autosave.value_or(true);
  parts.core.game.session->autosave().setAutosaveEnabled(autosave);
  parts.core.ui.setSetting(AutosaveSetting, autosave);
  parts.venues.bulkTrades.start();
  parts.core.ui.show("hud");
  parts.field.fieldNumbers.emplace(parts.core.ui,
                                   parts.core.scene->field().rules().transition.frameSeconds);
  // The tuning panel tunes the game's ruleset, sets the speed of its clock, pauses it and jumps it.
  // It is attached last and detached first, so it never points at a game half built or half gone.
  parts.core.debugUi.tuning().attach(
      {.files = &parts.core.files, .store = &session.rules().store(), .clock = &session.clock()});
  parts.core.debugUi.tuning().addTab(partnerTab(session));
}

} // namespace dwe::app::playing
