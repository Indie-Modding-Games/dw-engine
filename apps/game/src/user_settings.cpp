#include "user_settings.hpp"

#include <dwe/assets/file_system.hpp>
#include <dwe/assets/yaml_reader.hpp>
#include <dwe/core/log.hpp>
#include <dwe/core/yaml.hpp>
#include <dwe/platform/platform.hpp>
#include <dwe/ui/skin.hpp>

#include <format>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>
#include <utility>

#include "common.hpp"
#include "messages.hpp"

namespace dwe::app {
namespace {

// The settings file in the game's user data folder (common.hpp).
constexpr std::string_view SettingsFileName = "settings.yaml";

constexpr std::string_view LanguageKey = "language";
constexpr std::string_view TextFontKey = "text_font";
constexpr std::string_view UiAddonKey = "ui_addon";
constexpr std::string_view UiPluginsKey = "ui_plugins";
constexpr std::string_view MinimapKey = "minimap";
constexpr std::string_view MinimapSizeKey = "minimap_size";
constexpr std::string_view FullscreenKey = "fullscreen";
constexpr std::string_view VsyncKey = "vsync";
constexpr std::string_view UiScaleKey = "ui_scale";
constexpr std::string_view FreeExplorationKey = "free_exploration";
constexpr std::string_view SmoothMotionKey = "smooth_motion";
constexpr std::string_view SaveNoticeKey = "save_notice";
constexpr std::string_view AutosaveKey = "autosave";
constexpr std::string_view DigitalTimeKey = "digital_time";
constexpr std::string_view BulkTradesKey = "bulk_trades";
constexpr std::string_view EvolutionRequirementsKey = "evolution_requirements";
constexpr std::string_view TranslatedSignsKey = "translated_signs";
constexpr std::string_view ModelCharactersKey = "model_characters";
constexpr std::string_view StatusExtrasKey = "status_extras";
constexpr std::string_view CanonicalStagesKey = "canonical_stages";
constexpr std::string_view RareItemsKey = "rare_items";
constexpr std::string_view WalkControlKey = "walk_control";
constexpr std::string_view LongNamesKey = "long_names";
constexpr std::string_view ShopJobBarKey = "shop_job_bar";
constexpr std::string_view NameSpacingKey = "name_spacing";
constexpr std::string_view ContinuousMusicKey = "continuous_music";
constexpr std::string_view NeedBubbleStackKey = "need_bubble_stack";
constexpr std::string_view NeedMetersKey = "need_meters";
constexpr std::string_view DangerAlertKey = "danger_alert";
constexpr std::string_view WorldMapKey = "world_map";
constexpr std::string_view ChibiStyleKey = "chibi_style";
constexpr std::string_view MinimapEnemiesKey = "minimap_enemies";
constexpr std::string_view MinimapItemsKey = "minimap_items";
constexpr std::string_view ShadowsKey = "shadows";
constexpr std::string_view EnhancedLightingKey = "enhanced_lighting";
constexpr std::string_view VividColorsKey = "vivid_colors";
constexpr std::string_view SceneryQualityKey = "scenery_quality";
constexpr std::string_view AntialiasingKey = "antialiasing";
constexpr std::string_view TextureFilterKey = "texture_filter";
constexpr std::string_view RenderScaleKey = "render_scale";
constexpr std::string_view FrameLimitKey = "frame_limit";
constexpr std::string_view AutoQualityKey = "auto_quality";
constexpr std::string_view WeatherKey = "weather";
constexpr std::string_view SeasonsKey = "seasons";
constexpr std::string_view HdSceneryKey = "hd_scenery";
constexpr std::string_view MusicVolumeKey = "music_volume";
constexpr std::string_view EffectsVolumeKey = "effects_volume";
constexpr std::string_view ReverbKey = "reverb";
constexpr std::string_view BattleSpeedKey = "battle_speed";
constexpr std::string_view EnemyHpBarsKey = "enemy_hp_bars";
constexpr std::string_view ShopExtrasKey = "shop_extras";
constexpr std::string_view FavoriteFoodKey = "favorite_food";
constexpr std::string_view WidescreenPicturesKey = "widescreen_pictures";
constexpr std::string_view DevToolsKey = "dev_tools";
constexpr std::string_view DevOptionsMovedKey = "dev_options_moved";
constexpr std::string_view GymSessionsKey = "gym_sessions";
constexpr std::string_view FpsLimitKey = "fps_limit";
constexpr std::string_view LowPowerKey = "low_power";
constexpr std::string_view RefreshRateKey = "refresh_rate";
constexpr std::string_view TouchScaleKey = "touch_scale";
constexpr std::string_view TouchOpacityKey = "touch_opacity";
constexpr std::string_view LauncherTextSizeKey = "launcher_text_size";
constexpr std::string_view LauncherHighContrastKey = "launcher_high_contrast";
constexpr std::string_view LauncherAutoStartKey = "launcher_auto_start";
constexpr std::string_view LauncherDownloadOnNoticeKey = "launcher_download_on_notice";
constexpr std::string_view LauncherChannelKey = "launcher_channel";
constexpr std::string_view LauncherSeenVersionKey = "launcher_seen_version";
constexpr std::string_view OnlineNameKey = "online_name";
constexpr std::string_view OnlineIconKey = "online_icon";
constexpr std::string_view OnlineWinsKey = "online_wins";
constexpr std::string_view OnlineLossesKey = "online_losses";
constexpr std::string_view OnlineRelayOnlyKey = "online_relay_only";
constexpr std::string_view QuickBattleStartKey = "quick_battle_start";
constexpr std::string_view DifficultyKey = "difficulty";
constexpr std::string_view ShopJobModeKey = "shop_job_mode";
constexpr std::string_view CoopDifficultyKey = "coop_difficulty";
constexpr std::string_view RoamingRareChanceKey = "roaming_rare_chance";
constexpr std::string_view BattleStartStanceKey = "battle_start_stance";
constexpr std::string_view CoopOpenToJoinKey = "coop_open_to_join";
constexpr std::string_view CoopSeatKey = "coop_seat";
constexpr std::string_view CoopRoamKey = "coop_roam";
constexpr std::string_view SkipEvolutionKey = "skip_evolution";
constexpr std::string_view HoldToCancelEvolutionKey = "hold_to_cancel_evolution";
constexpr std::string_view EvolutionTimerInfoKey = "evolution_timer_info";
constexpr std::string_view ChooseEggAfterLivesLostKey = "choose_egg_after_lives_lost";
constexpr std::string_view RandomEligibleEvolutionKey = "random_eligible_evolution";
constexpr std::string_view GenerousTalkKey = "generous_talk";
constexpr std::string_view ExtraToiletsKey = "extra_toilets";
constexpr std::string_view PoopCleanupKey = "poop_cleanup";
constexpr std::string_view AngemonEventZoneKey = "angemon_event_zone";
constexpr std::string_view WhamonInWaterKey = "whamon_in_water";
constexpr std::string_view BoostedTechniquesKey = "boosted_techniques";

} // namespace

core::Result<UserSettings> parseUserSettings(std::string_view yaml) {
  auto tree = core::parseYaml(yaml);
  if (!tree) {
    return std::unexpected{tree.error()};
  }
  assets::YamlReader reader;
  UserSettings settings;
  if (!tree->isMapping()) {
    reader.fail(*tree, messages::UserSettingsWhat);
  } else {
    if (const core::YamlNode* language = tree->find(LanguageKey)) {
      settings.language = reader.text(*language);
    }
    if (const core::YamlNode* textFont = tree->find(TextFontKey)) {
      settings.textFont = reader.text(*textFont);
    }
    if (const core::YamlNode* uiSkin = tree->find(ui::UiSkinSetting)) {
      settings.uiSkin = reader.text(*uiSkin);
    }
    if (const core::YamlNode* uiAddon = tree->find(UiAddonKey)) {
      settings.uiAddon = reader.text(*uiAddon);
    }
    if (const core::YamlNode* uiPlugins = tree->find(UiPluginsKey)) {
      settings.uiPlugins = reader.boolean(*uiPlugins);
    }
    if (const core::YamlNode* minimap = tree->find(MinimapKey)) {
      settings.minimap = reader.text(*minimap);
    }
    if (const core::YamlNode* size = tree->find(MinimapSizeKey)) {
      settings.minimapSize = reader.text(*size);
    }
    if (const core::YamlNode* fullscreen = tree->find(FullscreenKey)) {
      settings.fullscreen = reader.boolean(*fullscreen);
    }
    if (const core::YamlNode* vsync = tree->find(VsyncKey)) {
      settings.vsync = reader.boolean(*vsync);
    }
    if (const core::YamlNode* scale = tree->find(UiScaleKey)) {
      settings.uiScale = reader.number(*scale);
    }
    if (const core::YamlNode* explore = tree->find(FreeExplorationKey)) {
      settings.freeExploration = reader.boolean(*explore);
    }
    if (const core::YamlNode* smooth = tree->find(SmoothMotionKey)) {
      settings.smoothMotion = reader.boolean(*smooth);
    }
    if (const core::YamlNode* notice = tree->find(SaveNoticeKey)) {
      settings.saveNotice = reader.boolean(*notice);
    }
    if (const core::YamlNode* autosave = tree->find(AutosaveKey)) {
      settings.autosave = reader.boolean(*autosave);
    }
    if (const core::YamlNode* digits = tree->find(DigitalTimeKey)) {
      settings.digitalTime = reader.boolean(*digits);
    }
    if (const core::YamlNode* bulk = tree->find(BulkTradesKey)) {
      settings.bulkTrades = reader.boolean(*bulk);
    }
    if (const core::YamlNode* shown = tree->find(EvolutionRequirementsKey)) {
      settings.evolutionRequirements = reader.boolean(*shown);
    }
    if (const core::YamlNode* signs = tree->find(TranslatedSignsKey)) {
      settings.translatedSigns = reader.boolean(*signs);
    }
    if (const core::YamlNode* models = tree->find(ModelCharactersKey)) {
      settings.modelCharacters = reader.boolean(*models);
    }
    if (const core::YamlNode* extras = tree->find(StatusExtrasKey)) {
      settings.statusExtras = reader.boolean(*extras);
    }
    if (const core::YamlNode* stages = tree->find(CanonicalStagesKey)) {
      settings.canonicalStages = reader.boolean(*stages);
    }
    if (const core::YamlNode* rare = tree->find(RareItemsKey)) {
      settings.rareItems = reader.boolean(*rare);
    }
    if (const core::YamlNode* walk = tree->find(WalkControlKey)) {
      settings.walkControl = reader.text(*walk);
    }
    if (const core::YamlNode* names = tree->find(LongNamesKey)) {
      settings.longNames = reader.boolean(*names);
    }
    if (const core::YamlNode* bar = tree->find(ShopJobBarKey)) {
      settings.shopJobBar = reader.boolean(*bar);
    }
    if (const core::YamlNode* spacing = tree->find(NameSpacingKey)) {
      settings.nameSpacing = reader.boolean(*spacing);
    }
    if (const core::YamlNode* music = tree->find(ContinuousMusicKey)) {
      settings.continuousMusic = reader.boolean(*music);
    }
    if (const core::YamlNode* stack = tree->find(NeedBubbleStackKey)) {
      settings.needBubbleStack = reader.boolean(*stack);
    }
    if (const core::YamlNode* meters = tree->find(NeedMetersKey)) {
      settings.needMeters = reader.boolean(*meters);
    }
    if (const core::YamlNode* danger = tree->find(DangerAlertKey)) {
      settings.dangerAlert = reader.boolean(*danger);
    }
    if (const core::YamlNode* worldMap = tree->find(WorldMapKey)) {
      settings.worldMap = reader.boolean(*worldMap);
    }
    if (const core::YamlNode* chibi = tree->find(ChibiStyleKey)) {
      settings.chibiStyle = reader.text(*chibi);
    }
    if (const core::YamlNode* enemies = tree->find(MinimapEnemiesKey)) {
      settings.minimapEnemies = reader.boolean(*enemies);
    }
    if (const core::YamlNode* items = tree->find(MinimapItemsKey)) {
      settings.minimapItems = reader.boolean(*items);
    }
    if (const core::YamlNode* shadows = tree->find(ShadowsKey)) {
      settings.shadows = reader.text(*shadows);
    }
    if (const core::YamlNode* lighting = tree->find(EnhancedLightingKey)) {
      settings.enhancedLighting = reader.boolean(*lighting);
    }
    if (const core::YamlNode* vivid = tree->find(VividColorsKey)) {
      settings.vividColors = reader.boolean(*vivid);
    }
    if (const core::YamlNode* quality = tree->find(SceneryQualityKey)) {
      settings.sceneryQuality = reader.text(*quality);
    }
    if (const core::YamlNode* antialiasing = tree->find(AntialiasingKey)) {
      settings.antialiasing = reader.boolean(*antialiasing);
    }
    if (const core::YamlNode* filter = tree->find(TextureFilterKey)) {
      settings.textureFilter = reader.text(*filter);
    }
    if (const core::YamlNode* scale = tree->find(RenderScaleKey)) {
      settings.renderScale = reader.text(*scale);
    }
    if (const core::YamlNode* limit = tree->find(FrameLimitKey)) {
      settings.frameLimit = reader.text(*limit);
    }
    if (const core::YamlNode* tuning = tree->find(AutoQualityKey)) {
      settings.autoQuality = reader.boolean(*tuning);
    }
    if (const core::YamlNode* weather = tree->find(WeatherKey)) {
      settings.weather = reader.boolean(*weather);
    }
    if (const core::YamlNode* seasons = tree->find(SeasonsKey)) {
      settings.seasons = reader.boolean(*seasons);
    }
    if (const core::YamlNode* hd = tree->find(HdSceneryKey)) {
      settings.hdScenery = reader.boolean(*hd);
    }
    if (const core::YamlNode* music = tree->find(MusicVolumeKey)) {
      settings.musicVolume = reader.integer<int>(*music);
    }
    if (const core::YamlNode* effects = tree->find(EffectsVolumeKey)) {
      settings.effectsVolume = reader.integer<int>(*effects);
    }
    if (const core::YamlNode* reverb = tree->find(ReverbKey)) {
      settings.reverb = reader.boolean(*reverb);
    }
    if (const core::YamlNode* speed = tree->find(BattleSpeedKey)) {
      settings.battleSpeed = reader.text(*speed);
    }
    if (const core::YamlNode* bars = tree->find(EnemyHpBarsKey)) {
      settings.enemyHpBars = reader.boolean(*bars);
    }
    if (const core::YamlNode* sessions = tree->find(GymSessionsKey)) {
      settings.gymSessions = reader.integer<int>(*sessions);
    }
    for (const auto& [key, number] :
         {std::pair{FpsLimitKey, &UserSettings::fpsLimit},
          std::pair{RefreshRateKey, &UserSettings::refreshRate},
          std::pair{TouchScaleKey, &UserSettings::touchScale},
          std::pair{TouchOpacityKey, &UserSettings::touchOpacity},
          std::pair{LauncherTextSizeKey, &UserSettings::launcherTextSize}}) {
      if (const core::YamlNode* value = tree->find(key)) {
        settings.*number = reader.integer<int>(*value);
      }
    }
    if (const core::YamlNode* channel = tree->find(LauncherChannelKey)) {
      settings.launcherChannel = reader.text(*channel);
    }
    if (const core::YamlNode* seen = tree->find(LauncherSeenVersionKey)) {
      settings.launcherSeenVersion = reader.text(*seen);
    }
    if (const core::YamlNode* name = tree->find(OnlineNameKey)) {
      settings.onlineName = reader.text(*name);
    }
    if (const core::YamlNode* icon = tree->find(OnlineIconKey)) {
      settings.onlineIcon = reader.text(*icon);
    }
    if (const core::YamlNode* seat = tree->find(CoopSeatKey)) {
      settings.coopSeat = reader.text(*seat);
    }
    if (const core::YamlNode* wins = tree->find(OnlineWinsKey)) {
      settings.onlineWins = reader.integer<int>(*wins);
    }
    if (const core::YamlNode* losses = tree->find(OnlineLossesKey)) {
      settings.onlineLosses = reader.integer<int>(*losses);
    }
    for (const auto& [key, flag] :
         {std::pair{QuickBattleStartKey, &UserSettings::quickBattleStart},
          std::pair{OnlineRelayOnlyKey, &UserSettings::onlineRelayOnly},
          std::pair{LauncherAutoStartKey, &UserSettings::launcherAutoStart},
          std::pair{LowPowerKey, &UserSettings::lowPower},
          std::pair{LauncherHighContrastKey, &UserSettings::launcherHighContrast},
          std::pair{LauncherDownloadOnNoticeKey, &UserSettings::launcherDownloadOnNotice},
          std::pair{SkipEvolutionKey, &UserSettings::skipEvolution},
          std::pair{HoldToCancelEvolutionKey, &UserSettings::holdToCancelEvolution},
          std::pair{EvolutionTimerInfoKey, &UserSettings::evolutionTimerInfo},
          std::pair{ChooseEggAfterLivesLostKey, &UserSettings::chooseEggAfterLivesLost},
          std::pair{RandomEligibleEvolutionKey, &UserSettings::randomEligibleEvolution},
          std::pair{GenerousTalkKey, &UserSettings::generousTalk},
          std::pair{ExtraToiletsKey, &UserSettings::extraToilets},
          std::pair{PoopCleanupKey, &UserSettings::poopCleanup},
          std::pair{AngemonEventZoneKey, &UserSettings::angemonEventZone},
          std::pair{WhamonInWaterKey, &UserSettings::whamonInWater},
          std::pair{BoostedTechniquesKey, &UserSettings::boostedTechniques},
          std::pair{CoopOpenToJoinKey, &UserSettings::coopOpenToJoin}}) {
      if (const core::YamlNode* value = tree->find(key)) {
        settings.*flag = reader.boolean(*value);
      }
    }
    if (const core::YamlNode* difficulty = tree->find(DifficultyKey)) {
      settings.difficulty = reader.text(*difficulty);
    }
    if (const core::YamlNode* coopDifficulty = tree->find(CoopDifficultyKey)) {
      settings.coopDifficulty = reader.text(*coopDifficulty);
    }
    if (const core::YamlNode* coopRoam = tree->find(CoopRoamKey)) {
      settings.coopRoam = reader.text(*coopRoam);
    }
    if (const core::YamlNode* shopJob = tree->find(ShopJobModeKey)) {
      settings.shopJobMode = reader.text(*shopJob);
    }
    if (const core::YamlNode* roamingRares = tree->find(RoamingRareChanceKey)) {
      settings.roamingRareChance = reader.text(*roamingRares);
    }
    if (const core::YamlNode* stance = tree->find(BattleStartStanceKey)) {
      settings.battleStartStance = reader.text(*stance);
    }
    if (const core::YamlNode* extras = tree->find(ShopExtrasKey)) {
      settings.shopExtras = reader.boolean(*extras);
    }
    if (const core::YamlNode* favorite = tree->find(FavoriteFoodKey)) {
      settings.favoriteFood = reader.boolean(*favorite);
    }
    if (const core::YamlNode* wide = tree->find(WidescreenPicturesKey)) {
      settings.widescreenPictures = reader.boolean(*wide);
    }
    if (const core::YamlNode* tools = tree->find(DevToolsKey)) {
      settings.devTools = reader.boolean(*tools);
    }
    if (const core::YamlNode* moved = tree->find(DevOptionsMovedKey)) {
      settings.devOptionsMoved = reader.boolean(*moved);
    }
  }
  return reader.finish(std::move(settings), messages::UserSettingsContext);
}

core::Result<std::string> formatUserSettings(const UserSettings& settings) {
  core::YamlNode root = core::YamlNode::mapping();
  if (settings.language) {
    root.set(std::string{LanguageKey}, core::YamlNode::scalar(*settings.language));
  }
  if (settings.textFont) {
    root.set(std::string{TextFontKey}, core::YamlNode::scalar(*settings.textFont));
  }
  if (settings.uiSkin) {
    root.set(std::string{ui::UiSkinSetting}, core::YamlNode::scalar(*settings.uiSkin));
  }
  if (settings.uiAddon) {
    root.set(std::string{UiAddonKey}, core::YamlNode::scalar(*settings.uiAddon));
  }
  if (settings.uiPlugins) {
    root.set(std::string{UiPluginsKey},
             core::YamlNode::scalar(*settings.uiPlugins ? "true" : "false"));
  }
  if (settings.minimap) {
    root.set(std::string{MinimapKey}, core::YamlNode::scalar(*settings.minimap));
  }
  if (settings.minimapSize) {
    root.set(std::string{MinimapSizeKey}, core::YamlNode::scalar(*settings.minimapSize));
  }
  if (settings.fullscreen) {
    root.set(std::string{FullscreenKey},
             core::YamlNode::scalar(*settings.fullscreen ? "true" : "false"));
  }
  if (settings.vsync) {
    root.set(std::string{VsyncKey}, core::YamlNode::scalar(*settings.vsync ? "true" : "false"));
  }
  if (settings.uiScale) {
    root.set(std::string{UiScaleKey}, core::YamlNode::scalar(std::format("{}", *settings.uiScale)));
  }
  if (settings.freeExploration) {
    root.set(std::string{FreeExplorationKey},
             core::YamlNode::scalar(*settings.freeExploration ? "true" : "false"));
  }
  if (settings.smoothMotion) {
    root.set(std::string{SmoothMotionKey},
             core::YamlNode::scalar(*settings.smoothMotion ? "true" : "false"));
  }
  if (settings.saveNotice) {
    root.set(std::string{SaveNoticeKey},
             core::YamlNode::scalar(*settings.saveNotice ? "true" : "false"));
  }
  if (settings.autosave) {
    root.set(std::string{AutosaveKey},
             core::YamlNode::scalar(*settings.autosave ? "true" : "false"));
  }
  if (settings.digitalTime) {
    root.set(std::string{DigitalTimeKey},
             core::YamlNode::scalar(*settings.digitalTime ? "true" : "false"));
  }
  if (settings.bulkTrades) {
    root.set(std::string{BulkTradesKey},
             core::YamlNode::scalar(*settings.bulkTrades ? "true" : "false"));
  }
  if (settings.evolutionRequirements) {
    root.set(std::string{EvolutionRequirementsKey},
             core::YamlNode::scalar(*settings.evolutionRequirements ? "true" : "false"));
  }
  if (settings.translatedSigns) {
    root.set(std::string{TranslatedSignsKey},
             core::YamlNode::scalar(*settings.translatedSigns ? "true" : "false"));
  }
  if (settings.modelCharacters) {
    root.set(std::string{ModelCharactersKey},
             core::YamlNode::scalar(*settings.modelCharacters ? "true" : "false"));
  }
  if (settings.statusExtras) {
    root.set(std::string{StatusExtrasKey},
             core::YamlNode::scalar(*settings.statusExtras ? "true" : "false"));
  }
  if (settings.canonicalStages) {
    root.set(std::string{CanonicalStagesKey},
             core::YamlNode::scalar(*settings.canonicalStages ? "true" : "false"));
  }
  if (settings.rareItems) {
    root.set(std::string{RareItemsKey},
             core::YamlNode::scalar(*settings.rareItems ? "true" : "false"));
  }
  if (settings.walkControl) {
    root.set(std::string{WalkControlKey}, core::YamlNode::scalar(*settings.walkControl));
  }
  if (settings.longNames) {
    root.set(std::string{LongNamesKey},
             core::YamlNode::scalar(*settings.longNames ? "true" : "false"));
  }
  if (settings.shopJobBar) {
    root.set(std::string{ShopJobBarKey},
             core::YamlNode::scalar(*settings.shopJobBar ? "true" : "false"));
  }
  if (settings.nameSpacing) {
    root.set(std::string{NameSpacingKey},
             core::YamlNode::scalar(*settings.nameSpacing ? "true" : "false"));
  }
  if (settings.continuousMusic) {
    root.set(std::string{ContinuousMusicKey},
             core::YamlNode::scalar(*settings.continuousMusic ? "true" : "false"));
  }
  if (settings.needBubbleStack) {
    root.set(std::string{NeedBubbleStackKey},
             core::YamlNode::scalar(*settings.needBubbleStack ? "true" : "false"));
  }
  if (settings.needMeters) {
    root.set(std::string{NeedMetersKey},
             core::YamlNode::scalar(*settings.needMeters ? "true" : "false"));
  }
  if (settings.dangerAlert) {
    root.set(std::string{DangerAlertKey},
             core::YamlNode::scalar(*settings.dangerAlert ? "true" : "false"));
  }
  if (settings.worldMap) {
    root.set(std::string{WorldMapKey},
             core::YamlNode::scalar(*settings.worldMap ? "true" : "false"));
  }
  if (settings.chibiStyle) {
    root.set(std::string{ChibiStyleKey}, core::YamlNode::scalar(*settings.chibiStyle));
  }
  if (settings.minimapEnemies) {
    root.set(std::string{MinimapEnemiesKey},
             core::YamlNode::scalar(*settings.minimapEnemies ? "true" : "false"));
  }
  if (settings.minimapItems) {
    root.set(std::string{MinimapItemsKey},
             core::YamlNode::scalar(*settings.minimapItems ? "true" : "false"));
  }
  if (settings.shadows) {
    root.set(std::string{ShadowsKey}, core::YamlNode::scalar(*settings.shadows));
  }
  if (settings.enhancedLighting) {
    root.set(std::string{EnhancedLightingKey},
             core::YamlNode::scalar(*settings.enhancedLighting ? "true" : "false"));
  }
  if (settings.vividColors) {
    root.set(std::string{VividColorsKey},
             core::YamlNode::scalar(*settings.vividColors ? "true" : "false"));
  }
  if (settings.sceneryQuality) {
    root.set(std::string{SceneryQualityKey}, core::YamlNode::scalar(*settings.sceneryQuality));
  }
  if (settings.antialiasing) {
    root.set(std::string{AntialiasingKey},
             core::YamlNode::scalar(*settings.antialiasing ? "true" : "false"));
  }
  if (settings.textureFilter) {
    root.set(std::string{TextureFilterKey}, core::YamlNode::scalar(*settings.textureFilter));
  }
  if (settings.renderScale) {
    root.set(std::string{RenderScaleKey}, core::YamlNode::scalar(*settings.renderScale));
  }
  if (settings.frameLimit) {
    root.set(std::string{FrameLimitKey}, core::YamlNode::scalar(*settings.frameLimit));
  }
  if (settings.autoQuality) {
    root.set(std::string{AutoQualityKey},
             core::YamlNode::scalar(*settings.autoQuality ? "true" : "false"));
  }
  if (settings.weather) {
    root.set(std::string{WeatherKey}, core::YamlNode::scalar(*settings.weather ? "true" : "false"));
  }
  if (settings.seasons) {
    root.set(std::string{SeasonsKey}, core::YamlNode::scalar(*settings.seasons ? "true" : "false"));
  }
  if (settings.hdScenery) {
    root.set(std::string{HdSceneryKey},
             core::YamlNode::scalar(*settings.hdScenery ? "true" : "false"));
  }
  if (settings.musicVolume) {
    root.set(std::string{MusicVolumeKey},
             core::YamlNode::scalar(std::to_string(*settings.musicVolume)));
  }
  if (settings.effectsVolume) {
    root.set(std::string{EffectsVolumeKey},
             core::YamlNode::scalar(std::to_string(*settings.effectsVolume)));
  }
  if (settings.reverb) {
    root.set(std::string{ReverbKey}, core::YamlNode::scalar(*settings.reverb ? "true" : "false"));
  }
  if (settings.battleSpeed) {
    root.set(std::string{BattleSpeedKey}, core::YamlNode::scalar(*settings.battleSpeed));
  }
  if (settings.enemyHpBars) {
    root.set(std::string{EnemyHpBarsKey},
             core::YamlNode::scalar(*settings.enemyHpBars ? "true" : "false"));
  }
  if (settings.gymSessions) {
    root.set(std::string{GymSessionsKey},
             core::YamlNode::scalar(std::to_string(*settings.gymSessions)));
  }
  for (const auto& [key, number] :
       {std::pair{FpsLimitKey, &UserSettings::fpsLimit},
        std::pair{RefreshRateKey, &UserSettings::refreshRate},
        std::pair{TouchScaleKey, &UserSettings::touchScale},
        std::pair{TouchOpacityKey, &UserSettings::touchOpacity},
        std::pair{LauncherTextSizeKey, &UserSettings::launcherTextSize}}) {
    if (const std::optional<int>& value = settings.*number; value) {
      root.set(std::string{key}, core::YamlNode::scalar(std::to_string(*value)));
    }
  }
  if (settings.launcherChannel) {
    root.set(std::string{LauncherChannelKey}, core::YamlNode::scalar(*settings.launcherChannel));
  }
  if (settings.launcherSeenVersion) {
    root.set(std::string{LauncherSeenVersionKey},
             core::YamlNode::scalar(*settings.launcherSeenVersion));
  }
  if (settings.onlineName) {
    root.set(std::string{OnlineNameKey}, core::YamlNode::scalar(*settings.onlineName));
  }
  if (settings.onlineIcon) {
    root.set(std::string{OnlineIconKey}, core::YamlNode::scalar(*settings.onlineIcon));
  }
  if (settings.coopSeat) {
    root.set(std::string{CoopSeatKey}, core::YamlNode::scalar(*settings.coopSeat));
  }
  if (settings.onlineWins) {
    root.set(std::string{OnlineWinsKey},
             core::YamlNode::scalar(std::to_string(*settings.onlineWins)));
  }
  if (settings.onlineLosses) {
    root.set(std::string{OnlineLossesKey},
             core::YamlNode::scalar(std::to_string(*settings.onlineLosses)));
  }
  for (const auto& [key, flag] :
       {std::pair{QuickBattleStartKey, &UserSettings::quickBattleStart},
        std::pair{OnlineRelayOnlyKey, &UserSettings::onlineRelayOnly},
        std::pair{LauncherAutoStartKey, &UserSettings::launcherAutoStart},
        std::pair{LowPowerKey, &UserSettings::lowPower},
        std::pair{LauncherHighContrastKey, &UserSettings::launcherHighContrast},
        std::pair{LauncherDownloadOnNoticeKey, &UserSettings::launcherDownloadOnNotice},
        std::pair{SkipEvolutionKey, &UserSettings::skipEvolution},
        std::pair{HoldToCancelEvolutionKey, &UserSettings::holdToCancelEvolution},
        std::pair{EvolutionTimerInfoKey, &UserSettings::evolutionTimerInfo},
        std::pair{ChooseEggAfterLivesLostKey, &UserSettings::chooseEggAfterLivesLost},
        std::pair{RandomEligibleEvolutionKey, &UserSettings::randomEligibleEvolution},
        std::pair{GenerousTalkKey, &UserSettings::generousTalk},
        std::pair{ExtraToiletsKey, &UserSettings::extraToilets},
        std::pair{PoopCleanupKey, &UserSettings::poopCleanup},
        std::pair{AngemonEventZoneKey, &UserSettings::angemonEventZone},
        std::pair{WhamonInWaterKey, &UserSettings::whamonInWater},
        std::pair{BoostedTechniquesKey, &UserSettings::boostedTechniques},
        std::pair{CoopOpenToJoinKey, &UserSettings::coopOpenToJoin}}) {
    if (const std::optional<bool>& value = settings.*flag; value) {
      root.set(std::string{key}, core::YamlNode::scalar(*value ? "true" : "false"));
    }
  }
  if (settings.difficulty) {
    root.set(std::string{DifficultyKey}, core::YamlNode::scalar(*settings.difficulty));
  }
  if (settings.coopDifficulty) {
    root.set(std::string{CoopDifficultyKey}, core::YamlNode::scalar(*settings.coopDifficulty));
  }
  if (settings.coopRoam) {
    root.set(std::string{CoopRoamKey}, core::YamlNode::scalar(*settings.coopRoam));
  }
  if (settings.shopJobMode) {
    root.set(std::string{ShopJobModeKey}, core::YamlNode::scalar(*settings.shopJobMode));
  }
  if (settings.roamingRareChance) {
    root.set(std::string{RoamingRareChanceKey},
             core::YamlNode::scalar(*settings.roamingRareChance));
  }
  if (settings.battleStartStance) {
    root.set(std::string{BattleStartStanceKey},
             core::YamlNode::scalar(*settings.battleStartStance));
  }
  const auto flag = [&root](std::string_view key, const std::optional<bool>& value) {
    if (value) {
      root.set(std::string{key}, core::YamlNode::scalar(*value ? "true" : "false"));
    }
  };
  flag(ShopExtrasKey, settings.shopExtras);
  flag(FavoriteFoodKey, settings.favoriteFood);
  flag(WidescreenPicturesKey, settings.widescreenPictures);
  flag(DevToolsKey, settings.devTools);
  flag(DevOptionsMovedKey, settings.devOptionsMoved);
  return core::emitYaml(root);
}

bool migrateDevOptions(UserSettings& settings) {
  if (settings.devOptionsMoved.value_or(false)) {
    return false;
  }
  settings.devOptionsMoved = true;
  if (settings.freeExploration.value_or(false)) {
    settings.freeExploration = false;
  }
  if (settings.devTools.value_or(false)) {
    settings.devTools = false;
  }
  return true;
}

std::optional<std::filesystem::path> userSettingsFile() {
  auto folder = platform::userDataFolder(UserDataOrganization, UserDataApplication);
  if (!folder) {
    core::logWarning(messages::NoUserSettingsFolder, folder.error().message);
    return std::nullopt;
  }
  return *folder / SettingsFileName;
}

UserSettings loadUserSettings(const std::filesystem::path& file) {
  std::error_code error;
  if (!std::filesystem::exists(file, error)) {
    return {};
  }
  std::ifstream stream{file, std::ios::binary};
  const std::string text{std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}};
  if (!stream) {
    core::logWarning(messages::CannotReadUserSettings, assets::pathText(file),
                     messages::CannotOpenFile);
    return {};
  }
  auto settings = parseUserSettings(text);
  if (!settings) {
    core::logWarning(messages::CannotReadUserSettings, assets::pathText(file),
                     settings.error().message);
    return {};
  }
  return std::move(*settings);
}

void saveUserSettings(const std::filesystem::path& file, const UserSettings& settings) {
  auto text = formatUserSettings(settings);
  if (!text) {
    core::logWarning(messages::CannotWriteUserSettings, assets::pathText(file),
                     text.error().message);
    return;
  }
  std::ofstream stream{file, std::ios::binary | std::ios::trunc};
  stream << *text;
  if (!stream) {
    core::logWarning(messages::CannotWriteUserSettings, assets::pathText(file),
                     messages::CannotOpenFile);
  }
}

} // namespace dwe::app
