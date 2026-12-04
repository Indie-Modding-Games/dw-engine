#pragma once

#include <OptionId.hpp>
#include <RouteTable.hpp>
#include <dwe/ui/ui.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>
#include <utility>

#include "core/settings/UserConfig.hpp"
#include "dev_tools.hpp"

namespace dwe::app {

// The title screen's options (apps/docs/modules/apps/game.md, «In-game options»): the main menu's
// Options entry opens the pause menu's options page over the title, with its tabs, rows and help.
// TitleScreen opens it with title_options; the page sends title_options_back when it closes there.

// Read by the pause menu as it shows (with pause_menu.start_page): it opens over the title, so its
// game actions (save, back to the title) stay hidden and quit closes the game at once.
inline constexpr std::string_view MenuAtTitleSetting = "pause_menu.at_title";
// The widescreen pictures (an improvement, on by default; apps/docs/modules/apps/game.md,
// "Widescreen pictures"): the title's 4:3 pictures fill the window, cut and mirrored past their
// sides (ui/common/title_picture.lua), and the movies fill the window with their shape kept
// (MovieScreen::setFillWindow). Off keeps the original's framing: 4:3 on black.
inline constexpr std::string_view WidescreenPicturesSetting = "widescreen_pictures";
inline constexpr bool WidescreenPicturesDefault = true;

// An on/off option of the options page, kept in the user's settings.
struct GameToggle {
  // The option, and the UI setting of the same name.
  contract::OptionId option;
  std::optional<bool> UserSettings::* saved;
  // Its value while the player has not chosen one.
  bool fallback;
};

// The options only a running game applies (PlaySettingRoutes, with free exploration's switch of
// the developer menu), in the order of the options page; the other rows of the page (walk control,
// autosave, the graphics, the volumes, weather, seasons, the minimap, the display, skin, language
// and font) have the same handler at the title and in a game.
inline constexpr auto GameToggles = std::to_array<GameToggle>({
    {contract::OptionId::FreeExploration, &UserSettings::freeExploration, false},
    // Game tab.
    {contract::OptionId::WorldMap, &UserSettings::worldMap, true},
    {contract::OptionId::BulkTrades, &UserSettings::bulkTrades, true},
    {contract::OptionId::LongNames, &UserSettings::longNames, true},
    {contract::OptionId::EvolutionRequirements, &UserSettings::evolutionRequirements, true},
    {contract::OptionId::CanonicalStages, &UserSettings::canonicalStages, false},
    {contract::OptionId::StatusExtras, &UserSettings::statusExtras, true},
    {contract::OptionId::RareItems, &UserSettings::rareItems, false},
    {contract::OptionId::EnemyHpBars, &UserSettings::enemyHpBars, false},
    {contract::OptionId::QuickBattleStart, &UserSettings::quickBattleStart, false},
    {contract::OptionId::SkipEvolution, &UserSettings::skipEvolution, false},
    {contract::OptionId::HoldToCancelEvolution, &UserSettings::holdToCancelEvolution, true},
    {contract::OptionId::EvolutionTimerInfo, &UserSettings::evolutionTimerInfo, true},
    {contract::OptionId::ChooseEggAfterLivesLost, &UserSettings::chooseEggAfterLivesLost, false},
    {contract::OptionId::RandomEligibleEvolution, &UserSettings::randomEligibleEvolution, false},
    {contract::OptionId::GenerousTalk, &UserSettings::generousTalk, false},
    {contract::OptionId::ExtraToilets, &UserSettings::extraToilets, false},
    {contract::OptionId::PoopCleanup, &UserSettings::poopCleanup, true},
    {contract::OptionId::AngemonEventZone, &UserSettings::angemonEventZone, true},
    {contract::OptionId::WhamonInWater, &UserSettings::whamonInWater, true},
    {contract::OptionId::BoostedTechniques, &UserSettings::boostedTechniques, true},
    // Graphics tab.
    {contract::OptionId::SmoothMotion, &UserSettings::smoothMotion, true},
    {contract::OptionId::ModelCharacters, &UserSettings::modelCharacters, true},
    // Sound tab.
    {contract::OptionId::ContinuousMusic, &UserSettings::continuousMusic, true},
    // Interface tab.
    {contract::OptionId::TranslatedSigns, &UserSettings::translatedSigns, true},
    {contract::OptionId::MinimapEnemies, &UserSettings::minimapEnemies, true},
    {contract::OptionId::MinimapItems, &UserSettings::minimapItems, true},
    {contract::OptionId::DigitalTime, &UserSettings::digitalTime, true},
    {contract::OptionId::SaveNotice, &UserSettings::saveNotice, true},
    {contract::OptionId::NeedBubbleStack, &UserSettings::needBubbleStack, true},
    {contract::OptionId::ShopJobBar, &UserSettings::shopJobBar, true},
    {contract::OptionId::NameSpacing, &UserSettings::nameSpacing, true},
});

// The on/off options the UI applies by itself, at the title and in a game alike (the documents
// read their settings): shop extras, the favourite food, the widescreen pictures (the movies read
// it too, as each starts), the developer tools, the need meters and the danger alert (the game
// also reads it, to publish no marks while it is off).
inline constexpr auto UiToggles = std::to_array<GameToggle>({
    {contract::OptionId::ShopExtras, &UserSettings::shopExtras, false},
    {contract::OptionId::FavoriteFood, &UserSettings::favoriteFood, true},
    {contract::OptionId::WidescreenPictures, &UserSettings::widescreenPictures,
     WidescreenPicturesDefault},
    {contract::OptionId::DevTools, &UserSettings::devTools, DevToolsDefault},
    {contract::OptionId::NeedMeters, &UserSettings::needMeters, true},
    {contract::OptionId::DangerAlert, &UserSettings::dangerAlert, true},
});

// Publishes each option's saved value (or its fallback), so the page shows it before any game; the
// UI's own toggles too.
void publishGameToggles(ui::Ui& ui, const UserSettings& settings);

// Keeps a toggle's value in the settings, saves them and publishes it. A value that is not true or
// false changes nothing but publishes the kept one again.
void changeToggle(const GameToggle& toggle, const ui::UiValue& value, ui::Ui& ui,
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
