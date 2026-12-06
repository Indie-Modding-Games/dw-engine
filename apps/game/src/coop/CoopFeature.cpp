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

struct CoopFeature::Parts {
  explicit Parts(CoopDeps deps)
      : lobby{deps.files, deps.options, deps.ui, bus}, hud{deps.ui},
        whereabouts{std::move(deps.zoneOf)}, battles{deps.ui, bus}, trades{deps.ui},
        duels{deps.ui, battles.host()} {}

  modules::EventBus bus;
  CoopScreen lobby;
  CoopHud hud;
  CoopWhereabouts whereabouts;
  CoopBattlesGateway battles;
  CoopLeadBattles leadBattles;
  CoopTrades trades;
  CoopDuels duels;
  CoopTraining training;
  CoopEvents events;
  CoopSync sync;
};

CoopFeature::CoopFeature(CoopDeps deps) : parts_{std::make_unique<Parts>(std::move(deps))} {}

CoopFeature::~CoopFeature() = default;

modules::EventBus& CoopFeature::bus() {
  return parts_->bus;
}

CoopScreen& CoopFeature::lobby() {
  return parts_->lobby;
}

CoopHud& CoopFeature::hud() {
  return parts_->hud;
}

CoopWhereabouts& CoopFeature::whereabouts() {
  return parts_->whereabouts;
}

CoopBattlesGateway& CoopFeature::battles() {
  return parts_->battles;
}

CoopLeadBattles& CoopFeature::leadBattles() {
  return parts_->leadBattles;
}

CoopTrades& CoopFeature::trades() {
  return parts_->trades;
}

CoopDuels& CoopFeature::duels() {
  return parts_->duels;
}

CoopTraining& CoopFeature::training() {
  return parts_->training;
}

CoopEvents& CoopFeature::events() {
  return parts_->events;
}

CoopSync& CoopFeature::sync() {
  return parts_->sync;
}

core::Result<void> CoopFeature::addRoutes(routing::CommandRouter& /*router*/) {
  return {};
}

} // namespace dwe::app
