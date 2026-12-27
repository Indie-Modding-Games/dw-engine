#include "core/settings/StyleOptions.hpp"

#include "core/settings/BattleRewardOptions.hpp"
#include "rule_options.hpp"

namespace dwe::app {

assets::MapArt mapArtOf(const std::optional<std::string>& saved) {
  return saved == ClassicStyle ? assets::MapArt::Classic : assets::MapArt::Retail;
}

std::string_view itemArtOf(const std::optional<std::string>& saved) {
  return saved == ClassicStyle ? ClassicStyle : RetailStyle;
}

bool keepsOriginalContent(const UserSettings& settings) {
  return !settings.rules.cardShop.value_or(true) &&
         !settings.rules.boostedTechniques.value_or(true) &&
         !settings.tweaks.poopCleanup.value_or(true) &&
         battleBitsMultiplier(settings.rules.battleBits) == 1 &&
         roamingRareStep(settings.rules.roamingRareChance) == RoamingRareOriginal;
}

void StyleOptions::publish() {
  const UiSettings& saved = context_.config.settings.ui;
  const bool renewedMaps = mapArtOf(saved.mapArt) == assets::MapArt::Retail;
  context_.ui.setSetting(MapArtSetting, std::string{renewedMaps ? RetailStyle : ClassicStyle});
  context_.ui.setSetting(ItemArtSetting, std::string{itemArtOf(saved.itemArt)});
}

void StyleOptions::choose(std::optional<std::string>& saved, const ui::UiValue& value) {
  if (const std::string* style = textOf(value);
      style != nullptr && (*style == ClassicStyle || *style == RetailStyle)) {
    saved = *style;
  }
  publish();
  context_.keep([](PlaySession& play) { play.applyPlayOptions(); });
}

} // namespace dwe::app
