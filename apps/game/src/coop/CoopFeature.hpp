#pragma once

#include <CommandRouter.hpp>
#include <EventBus.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>
#include <dwe/ui/ui.hpp>

#include <memory>

#include "coop/roam/CoopRoam.hpp"
#include "options.hpp"

namespace dwe::app {

class CoopBattlesGateway;
class CoopDuels;
class CoopEvents;
class CoopHud;
class CoopLeadBattles;
class CoopScreen;
class CoopSync;
class CoopTrades;
class CoopTraining;

// What the co-op game needs; they must outlive the feature. zoneOf names a map for the free roam's
// zone notices (empty while no game runs).
struct CoopDeps {
  const assets::VirtualFileSystem& files;
  const Options& options;
  ui::Ui& ui;
  CoopWhereabouts::ZoneOf zoneOf;
};

// The co-op game (plan D1): the lobby and its connection, the HUD over the others, and the shared
// battles, trades, duels, training clock and events. The app's co-op glue drives its parts each
// frame; the UI's coop_* and online room commands reach them through addRoutes.
class CoopFeature {
public:
  [[nodiscard]] static std::unique_ptr<CoopFeature> create(CoopDeps deps);
  ~CoopFeature();
  CoopFeature(const CoopFeature&) = delete;
  CoopFeature& operator=(const CoopFeature&) = delete;

  core::Result<void> addRoutes(routing::CommandRouter& router);

  // What the lobby and the battles tell the app's co-op glue (CoopLobbyEvents.hpp,
  // CoopBattleEvents.hpp); the glue drains it where it reads them.
  [[nodiscard]] modules::EventBus& bus();
  [[nodiscard]] CoopScreen& lobby();
  [[nodiscard]] CoopHud& hud();
  [[nodiscard]] CoopWhereabouts& whereabouts();
  [[nodiscard]] CoopBattlesGateway& battles();
  [[nodiscard]] CoopLeadBattles& leadBattles();
  [[nodiscard]] CoopTrades& trades();
  [[nodiscard]] CoopDuels& duels();
  [[nodiscard]] CoopTraining& training();
  [[nodiscard]] CoopEvents& events();
  [[nodiscard]] CoopSync& sync();

private:
  explicit CoopFeature(CoopDeps deps);

  struct Parts;
  std::unique_ptr<Parts> parts_;
};

} // namespace dwe::app
