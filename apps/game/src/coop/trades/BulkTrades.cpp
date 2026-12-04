#include "coop/trades/BulkTrades.hpp"

#include <dwe/session/card_shop.hpp>
#include <dwe/session/game_systems.hpp>
#include <dwe/ui/ui.hpp>

#include "bulk_amount.hpp"
#include "coop/trades/TradeScreen.hpp"
#include "core/settings/UserSettings.hpp"

namespace dwe::app {

void BulkTrades::start() {
  apply(deps_.settings.tweaks.bulkTrades.value_or(true));
}

void BulkTrades::change(bool enabled) {
  apply(enabled);
  deps_.settings.tweaks.bulkTrades = enabled;
  if (deps_.settingsFile) {
    saveUserSettings(*deps_.settingsFile, deps_.settings);
  }
}

void BulkTrades::apply(bool enabled) {
  deps_.trades.setBulk(enabled);
  if (deps_.systems.cardShop != nullptr) {
    deps_.systems.cardShop->setBulkPacks(enabled);
  }
  deps_.ui.setSetting(BulkTradesSetting, enabled);
}

} // namespace dwe::app
