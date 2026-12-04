#pragma once

#include <OptionId.hpp>
#include <RouteTable.hpp>
#include <dwe/core/error.hpp>
#include <dwe/ui/ui.hpp>

#include <optional>
#include <string_view>

#include "core/settings/UserSettings.hpp"
#include "play/session/PlayChoices.hpp"

namespace dwe::app {

struct PlayParts;
class SessionFeatures;

// The settings the game being played applies as the options change them, on the composition's
// option router while it runs (the title's toggles take them while none does): each keeps the
// choice in the player's settings, saves them and shows it.
class PlaySettingRoutes {
public:
  static constexpr std::string_view Name = "play_settings";
  static constexpr auto routes() {
    using contract::OptionId;
    using S = PlaySettingRoutes;
    using routing::on;
    return routing::commands(
        on<OptionId::FreeExploration>(&S::freeExploration),
        on<OptionId::SmoothMotion>(&S::smoothMotion),
        on<OptionId::WorldMap>(&S::shownFlag<OptionId::WorldMap, &UserSettings::worldMap>),
        on<OptionId::MinimapEnemies>(&S::minimapEnemies),
        on<OptionId::MinimapItems>(&S::minimapItems),
        on<OptionId::QuickBattleStart>(&S::playOption<OptionId::QuickBattleStart>),
        on<OptionId::SkipEvolution>(&S::playOption<OptionId::SkipEvolution>),
        on<OptionId::HoldToCancelEvolution>(&S::playOption<OptionId::HoldToCancelEvolution>),
        on<OptionId::EvolutionTimerInfo>(&S::playOption<OptionId::EvolutionTimerInfo>),
        on<OptionId::ChooseEggAfterLivesLost>(&S::playOption<OptionId::ChooseEggAfterLivesLost>),
        on<OptionId::RandomEligibleEvolution>(&S::playOption<OptionId::RandomEligibleEvolution>),
        on<OptionId::GenerousTalk>(&S::playOption<OptionId::GenerousTalk>),
        on<OptionId::ExtraToilets>(&S::playOption<OptionId::ExtraToilets>),
        on<OptionId::PoopCleanup>(&S::playOption<OptionId::PoopCleanup>),
        on<OptionId::AngemonEventZone>(&S::playOption<OptionId::AngemonEventZone>),
        on<OptionId::WhamonInWater>(&S::playOption<OptionId::WhamonInWater>),
        on<OptionId::BoostedTechniques>(&S::playOption<OptionId::BoostedTechniques>),
        on<OptionId::EnemyHpBars>(&S::enemyHpBars),
        on<OptionId::NeedBubbleStack>(
            &S::shownFlag<OptionId::NeedBubbleStack, &UserSettings::needBubbleStack>),
        on<OptionId::ShopJobBar>(&S::shownFlag<OptionId::ShopJobBar, &UserSettings::shopJobBar>),
        on<OptionId::NameSpacing>(&S::shownFlag<OptionId::NameSpacing, &UserSettings::nameSpacing>),
        on<OptionId::ContinuousMusic>(&S::continuousMusic),
        on<OptionId::DigitalTime>(&S::shownFlag<OptionId::DigitalTime, &UserSettings::digitalTime>),
        on<OptionId::BulkTrades>(&S::bulkTrades),
        on<OptionId::EvolutionRequirements>(
            &S::shownFlag<OptionId::EvolutionRequirements, &UserSettings::evolutionRequirements>),
        on<OptionId::CanonicalStages>(
            &S::shownFlag<OptionId::CanonicalStages, &UserSettings::canonicalStages>),
        on<OptionId::RareItems>(&S::rareItems), on<OptionId::LongNames>(&S::longNames),
        on<OptionId::StatusExtras>(
            &S::shownFlag<OptionId::StatusExtras, &UserSettings::statusExtras>),
        on<OptionId::ModelCharacters>(&S::modelCharacters),
        on<OptionId::TranslatedSigns>(&S::translatedSigns),
        on<OptionId::SaveNotice>(&S::saveNotice));
  }

  explicit PlaySettingRoutes(PlayParts& parts) : parts_(parts) {}

  // Puts the routes on the option router for as long as the game runs.
  core::Result<void> addTo(SessionFeatures& session);

private:
  // An on/off setting the UI reads and nothing else in the game.
  template <contract::OptionId Option, std::optional<bool> UserSettings::* Saved>
  void shownFlag(const ui::UiValue& value);
  template <contract::OptionId Option>
  void playOption(const ui::UiValue& value) {
    playing::choosePlayOption(parts_, contract::optionName(Option), value);
  }
  void freeExploration(const ui::UiValue& value);
  void smoothMotion(const ui::UiValue& value);
  void minimapEnemies(const ui::UiValue& value);
  void minimapItems(const ui::UiValue& value);
  void enemyHpBars(const ui::UiValue& value);
  void continuousMusic(const ui::UiValue& value);
  void bulkTrades(const ui::UiValue& value);
  void rareItems(const ui::UiValue& value);
  void longNames(const ui::UiValue& value);
  void modelCharacters(const ui::UiValue& value);
  void translatedSigns(const ui::UiValue& value);
  void saveNotice(const ui::UiValue& value);
  // Keeps the choice in the player's settings and saves them.
  void keep(std::optional<bool> UserSettings::* saved, bool on);

  PlayParts& parts_;
};

} // namespace dwe::app
