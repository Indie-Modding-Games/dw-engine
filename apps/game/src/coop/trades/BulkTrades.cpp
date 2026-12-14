#include "coop/trades/BulkTrades.hpp"

#include <CardShop.hpp>
#include <GameSystems.hpp>
#include <StoryScenes.hpp>
#include <Ui.hpp>

#include "bulk_amount.hpp"
#include "coop/trades/TradeScreen.hpp"
#include "core/settings/UserSettings.hpp"
#include "shop/shops/MeritShopScreen.hpp"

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
  deps_.merits.setBulk(enabled);
  if (deps_.systems.services.cardShop != nullptr) {
    deps_.systems.services.cardShop->packs().setBulkPacks(enabled);
  }
  if (deps_.systems.world.scenes != nullptr) {
    deps_.systems.world.scenes->setup().setImprovement(session::StoryImprovement::BulkTrades,
                                                       enabled);
  }
  deps_.ui.setSetting(BulkTradesSetting, enabled);
}

} // namespace dwe::app
