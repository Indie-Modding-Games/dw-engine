#pragma once

#include <CoreError.hpp>
#include <OptionId.hpp>
#include <RouteTable.hpp>
#include <Ui.hpp>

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
        on<OptionId::WorldMap>(&S::shownFlag<OptionId::WorldMap, &HudSettings::worldMap>),
        on<OptionId::MinimapEnemies>(&S::minimapEnemies),
        on<OptionId::MinimapItems>(&S::minimapItems),
        on<OptionId::QuickBattleStart>(&S::playOption<OptionId::QuickBattleStart>),
        on<OptionId::SkipEvolution>(&S::playOption<OptionId::SkipEvolution>),
        on<OptionId::FastTallies>(&S::playOption<OptionId::FastTallies>),
        on<OptionId::FrameTallPartner>(&S::playOption<OptionId::FrameTallPartner>),
        on<OptionId::AutoPause>(&S::playOption<OptionId::AutoPause>),
        on<OptionId::ReduceFlashes>(&S::playOption<OptionId::ReduceFlashes>),
        on<OptionId::IslandNature>(&S::playOption<OptionId::IslandNature>),
        on<OptionId::WalkAsRookie>(&S::playOption<OptionId::WalkAsRookie>),
        on<OptionId::StreamEffects>(&S::playOption<OptionId::StreamEffects>),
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
        on<OptionId::WeatherEffects>(&S::playOption<OptionId::WeatherEffects>),
        on<OptionId::CardShop>(&S::playOption<OptionId::CardShop>),
        on<OptionId::NotebookHints>(&S::playOption<OptionId::NotebookHints>),
        on<OptionId::FairTrades>(&S::playOption<OptionId::FairTrades>),
        on<OptionId::WildEvolution>(&S::playOption<OptionId::WildEvolution>),
        on<OptionId::EnemyHpBars>(&S::enemyHpBars),
        on<OptionId::NeedBubbleStack>(
            &S::shownFlag<OptionId::NeedBubbleStack, &HudSettings::needBubbleStack>),
        on<OptionId::ShopJobBar>(&S::shownFlag<OptionId::ShopJobBar, &HudSettings::shopJobBar>),
        on<OptionId::NameSpacing>(&S::shownFlag<OptionId::NameSpacing, &UiSettings::nameSpacing>),
        on<OptionId::ContinuousMusic>(&S::continuousMusic),
        on<OptionId::DigitalTime>(&S::shownFlag<OptionId::DigitalTime, &HudSettings::digitalTime>),
        on<OptionId::BulkTrades>(&S::bulkTrades),
        on<OptionId::EvolutionRequirements>(
            &S::shownFlag<OptionId::EvolutionRequirements, &HudSettings::evolutionRequirements>),
        on<OptionId::CanonicalStages>(
            &S::shownFlag<OptionId::CanonicalStages, &HudSettings::canonicalStages>),
        on<OptionId::RareItems>(&S::rareItems),
        on<OptionId::LongNames>(&S::namingFlag<OptionId::LongNames, &UiSettings::longNames>),
        on<OptionId::OptionalPartnerName>(
            &S::namingFlag<OptionId::OptionalPartnerName, &UiSettings::optionalPartnerName>),
        on<OptionId::StatusExtras>(
            &S::shownFlag<OptionId::StatusExtras, &HudSettings::statusExtras>),
        on<OptionId::ModelCharacters>(&S::modelCharacters),
        on<OptionId::TranslatedSigns>(&S::translatedSigns),
        on<OptionId::SaveNotice>(&S::saveNotice));
  }

  explicit PlaySettingRoutes(PlayParts& parts) : parts_(parts) {}

  // Puts the routes on the option router for as long as the game runs.
  core::Result<void> addTo(SessionFeatures& session);

private:
  // An on/off setting the UI reads and nothing else in the game.
  template <contract::OptionId Option, auto Saved>
  void shownFlag(const ui::UiValue& value);
  // An option of the naming box, which it applies from its next name.
  template <contract::OptionId Option, auto Saved>
  void namingFlag(const ui::UiValue& value);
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
  void modelCharacters(const ui::UiValue& value);
  void translatedSigns(const ui::UiValue& value);
  void saveNotice(const ui::UiValue& value);
  // Keeps the choice in the player's settings and saves them.
  void keep(SettingMember<bool> saved, bool on);

  PlayParts& parts_;
};

} // namespace dwe::app
