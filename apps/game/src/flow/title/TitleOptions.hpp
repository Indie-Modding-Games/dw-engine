#pragma once

#include <OptionId.hpp>
#include <RouteTable.hpp>
#include <Ui.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>
#include <utility>

#include "core/settings/UserConfig.hpp"
#include "dev_tools.hpp"

namespace dwe::app {

// The title screen's options (docs/modules/apps/game.md, «In-game options»): the main menu's
// Options entry opens the pause menu's options page over the title, with its tabs, rows and help.
// TitleScreen opens it with title_options; the page sends title_options_back when it closes there.

// Read by the pause menu as it shows (with pause_menu.start_page): it opens over the title, so its
// game actions (save, back to the title) stay hidden and quit closes the game at once.
inline constexpr std::string_view MenuAtTitleSetting = "pause_menu.at_title";
// The widescreen pictures (an improvement, on by default; docs/modules/apps/game.md,
// "Widescreen pictures"): the title's 4:3 pictures fill the window, cut and mirrored past their
// sides (ui/common/title_picture.lua), and the movies fill the window with their shape kept
// (MovieScreen::setFillWindow). Off keeps the original's framing: 4:3 on black.
inline constexpr std::string_view WidescreenPicturesSetting = "widescreen_pictures";
inline constexpr bool WidescreenPicturesDefault = true;

// An on/off option of the options page, kept in the user's settings.
struct GameToggle {
  // The option, and the UI setting of the same name.
  contract::OptionId option;
  SettingMember<bool> saved;
  // Its value while the player has not chosen one.
  bool fallback;
};

// The options only a running game applies (PlaySettingRoutes, with free exploration's switch of
// the developer menu), in the order of the options page; the other rows of the page (walk control,
// autosave, the graphics, the volumes, weather, seasons, the minimap, the display, skin, language
// and font) have the same handler at the title and in a game.
inline constexpr auto GameToggles = std::to_array<GameToggle>({
    {contract::OptionId::FreeExploration, &AppSettings::freeExploration, false},
    // Game tab.
    {contract::OptionId::WorldMap, &HudSettings::worldMap, true},
    {contract::OptionId::BulkTrades, &TweakSettings::bulkTrades, true},
    {contract::OptionId::NotebookHints, &TweakSettings::notebookHints, true},
    {contract::OptionId::LongNames, &UiSettings::longNames, true},
    {contract::OptionId::OptionalPartnerName, &UiSettings::optionalPartnerName, true},
    {contract::OptionId::EvolutionRequirements, &HudSettings::evolutionRequirements, true},
    {contract::OptionId::CanonicalStages, &HudSettings::canonicalStages, false},
    {contract::OptionId::StatusExtras, &HudSettings::statusExtras, true},
    {contract::OptionId::RareItems, &RuleSettings::rareItems, false},
    {contract::OptionId::EnemyHpBars, &HudSettings::enemyHpBars, false},
    {contract::OptionId::QuickBattleStart, &TweakSettings::quickBattleStart, false},
    {contract::OptionId::SkipEvolution, &TweakSettings::skipEvolution, false},
    {contract::OptionId::FastTallies, &TweakSettings::fastTallies, false},
    {contract::OptionId::FrameTallPartner, &TweakSettings::frameTallPartner, false},
    {contract::OptionId::AutoPause, &TweakSettings::autoPause, false},
    {contract::OptionId::WalkAsRookie, &TweakSettings::walkAsRookie, false},
    {contract::OptionId::StreamEffects, &TweakSettings::streamEffects, false},
    {contract::OptionId::HoldToCancelEvolution, &TweakSettings::holdToCancelEvolution, true},
    {contract::OptionId::EvolutionTimerInfo, &HudSettings::evolutionTimerInfo, true},
    {contract::OptionId::ChooseEggAfterLivesLost, &RuleSettings::chooseEggAfterLivesLost, false},
    {contract::OptionId::RandomEligibleEvolution, &RuleSettings::randomEligibleEvolution, false},
    {contract::OptionId::GenerousTalk, &TweakSettings::generousTalk, true},
    {contract::OptionId::ExtraToilets, &TweakSettings::extraToilets, false},
    {contract::OptionId::PoopCleanup, &TweakSettings::poopCleanup, true},
    {contract::OptionId::AngemonEventZone, &TweakSettings::angemonEventZone, true},
    {contract::OptionId::WhamonInWater, &TweakSettings::whamonInWater, true},
    {contract::OptionId::BoostedTechniques, &RuleSettings::boostedTechniques, true},
    {contract::OptionId::WeatherEffects, &RuleSettings::weatherEffects, true},
    {contract::OptionId::CardShop, &RuleSettings::cardShop, true},
    {contract::OptionId::FairTrades, &RuleSettings::fairTrades, true},
    {contract::OptionId::WildEvolution, &RuleSettings::wildEvolution, false},
    // Graphics tab.
    {contract::OptionId::SmoothMotion, &GraphicsSettings::smoothMotion, true},
    {contract::OptionId::ModelCharacters, &GraphicsSettings::modelCharacters, true},
    // Sound tab.
    {contract::OptionId::ContinuousMusic, &SoundSettings::continuousMusic, true},
    // Interface tab.
    {contract::OptionId::TranslatedSigns, &UiSettings::translatedSigns, true},
    {contract::OptionId::MinimapEnemies, &HudSettings::minimapEnemies, true},
    {contract::OptionId::MinimapItems, &HudSettings::minimapItems, true},
    {contract::OptionId::DigitalTime, &HudSettings::digitalTime, true},
    {contract::OptionId::SaveNotice, &HudSettings::saveNotice, true},
    {contract::OptionId::NeedBubbleStack, &HudSettings::needBubbleStack, true},
    {contract::OptionId::ShopJobBar, &HudSettings::shopJobBar, true},
    {contract::OptionId::NameSpacing, &UiSettings::nameSpacing, true},
    {contract::OptionId::ReduceFlashes, &UiSettings::reduceFlashes, false},
    {contract::OptionId::IslandNature, &UiSettings::islandNature, true},
});

// The on/off options the UI applies by itself, at the title and in a game alike (the documents
// read their settings): shop extras, the favourite food, the widescreen pictures (the movies read
// it too, as each starts), the developer tools, the need meters, the danger alert (the game
// also reads it, to publish no marks while it is off), the care menu and bubbles, sprint (the game
// reads both as it samples the keys), the battle bag's filter, the field menu's HP and MP, the
// farm bubble (the game reads it too, to publish none while it is off) and the reduced motion.
inline constexpr auto UiToggles = std::to_array<GameToggle>({
    {contract::OptionId::ShopExtras, &HudSettings::shopExtras, true},
    {contract::OptionId::RememberChartPlace, &HudSettings::rememberChartPlace, true},
    {contract::OptionId::AnimatedIcons, &HudSettings::animatedIcons, true},
    {contract::OptionId::FavoriteFood, &HudSettings::favoriteFood, true},
    {contract::OptionId::WidescreenPictures, &GraphicsSettings::widescreenPictures,
     WidescreenPicturesDefault},
    {contract::OptionId::DevTools, &AppSettings::devTools, DevToolsDefault},
    {contract::OptionId::NeedMeters, &HudSettings::needMeters, true},
    {contract::OptionId::DangerAlert, &HudSettings::dangerAlert, true},
    {contract::OptionId::CareMenu, &QualityOfLifeSettings::careMenu, true},
    {contract::OptionId::CareBubbles, &QualityOfLifeSettings::careBubbles, true},
    {contract::OptionId::Sprint, &QualityOfLifeSettings::sprint, true},
    {contract::OptionId::BattleBagFilter, &QualityOfLifeSettings::battleBagFilter, true},
    {contract::OptionId::MenuVitals, &QualityOfLifeSettings::menuVitals, true},
    {contract::OptionId::FarmBubble, &QualityOfLifeSettings::farmBubble, true},
    {contract::OptionId::DamageArrows, &QualityOfLifeSettings::damageArrows, true},
    {contract::OptionId::ReducedMotion, &UiSettings::reducedMotion, false},
});

// Publishes each option's saved value (or its fallback), so the page shows it before any game; the
// UI's own toggles too.
void publishGameToggles(ui::UiFrame& ui, const UserSettings& settings);

// Keeps a toggle's value in the settings, saves them and publishes it. A value that is not true or
// false changes nothing but publishes the kept one again.
void changeToggle(const GameToggle& toggle, const ui::UiValue& value, ui::UiFrame& ui,
                  UserConfig& config);

// The rows of one of those tables on the composition's option router (changeToggle).
template <const auto& Toggles>
class ToggleOptions {
public:
  static constexpr auto routes() {
    return []<std::size_t... At>(std::index_sequence<At...>) {
      return routing::commands(
          routing::on<Toggles.at(At).option>(&ToggleOptions::template change<At>)...);
    }(std::make_index_sequence<Toggles.size()>{});
  }

  ToggleOptions(ui::Ui& ui, UserConfig& config) : ui_{&ui}, config_{&config} {}

private:
  template <std::size_t At>
  void change(const ui::UiValue& value) {
    changeToggle(Toggles.at(At), value, *ui_, *config_);
  }

  ui::Ui* ui_;
  UserConfig* config_;
};

// The UI's own toggles, at any time.
class UiToggleOptions final : public ToggleOptions<UiToggles> {
public:
  static constexpr std::string_view Name = "ui_toggles";
  using ToggleOptions::ToggleOptions;
};

// The options only a game applies, kept for the next one while no game runs: out of the router
// while one does (SessionFeatures::addIdleOptions).
class TitleToggleOptions final : public ToggleOptions<GameToggles> {
public:
  static constexpr std::string_view Name = "title_toggles";
  using ToggleOptions::ToggleOptions;
};

} // namespace dwe::app
