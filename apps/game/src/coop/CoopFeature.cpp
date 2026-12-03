#include "CoopFeature.hpp"

#include <memory>
#include <utility>

#include "coop/battle_view/CoopLeadBattles.hpp"
#include "coop/battles/CoopBattlesGateway.hpp"
#include "coop/duels/CoopDuels.hpp"
#include "coop/events/CoopEvents.hpp"
#include "coop/hud/CoopHud.hpp"
#include "coop/lobby/CoopScreen.hpp"
#include "coop/trades/CoopTrades.hpp"
#include "coop/training/CoopTraining.hpp"
#include "coop/world/CoopSync.hpp"

namespace dwe::app {

std::unique_ptr<CoopFeature> CoopFeature::create(CoopDeps deps) {
  return std::unique_ptr<CoopFeature>{new CoopFeature{std::move(deps)}};
}

CoopFeature::CoopFeature(CoopDeps deps)
    : lobby_{std::make_unique<CoopScreen>(deps.files, deps.options, deps.ui)},
      hud_{std::make_unique<CoopHud>(deps.ui)},
      whereabouts_{std::make_unique<CoopWhereabouts>(std::move(deps.zoneOf))},
      battles_{std::make_unique<CoopBattlesGateway>(deps.ui)},
      leadBattles_{std::make_unique<CoopLeadBattles>()},
      trades_{std::make_unique<CoopTrades>(deps.ui)},
      duels_{std::make_unique<CoopDuels>(deps.ui, battles_->host())},
      training_{std::make_unique<CoopTraining>()}, events_{std::make_unique<CoopEvents>()},
      sync_{std::make_unique<CoopSync>()} {}

CoopFeature::~CoopFeature() = default;

core::Result<void> CoopFeature::addRoutes(routing::CommandRouter& /*router*/) {
  return {};
}

} // namespace dwe::app
