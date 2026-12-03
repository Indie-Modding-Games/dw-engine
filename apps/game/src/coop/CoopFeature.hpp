#pragma once

#include <CommandRouter.hpp>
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
  CoopFeature(CoopFeature&&) = delete;
  CoopFeature& operator=(CoopFeature&&) = delete;

  core::Result<void> addRoutes(routing::CommandRouter& router);

  [[nodiscard]] CoopScreen& lobby() { return *lobby_; }
  [[nodiscard]] CoopHud& hud() { return *hud_; }
  [[nodiscard]] CoopWhereabouts& whereabouts() { return *whereabouts_; }
  [[nodiscard]] CoopBattlesGateway& battles() { return *battles_; }
  [[nodiscard]] CoopLeadBattles& leadBattles() { return *leadBattles_; }
  [[nodiscard]] CoopTrades& trades() { return *trades_; }
  [[nodiscard]] CoopDuels& duels() { return *duels_; }
  [[nodiscard]] CoopTraining& training() { return *training_; }
  [[nodiscard]] CoopEvents& events() { return *events_; }
  [[nodiscard]] CoopSync& sync() { return *sync_; }

private:
  explicit CoopFeature(CoopDeps deps);

  std::unique_ptr<CoopScreen> lobby_;
  std::unique_ptr<CoopHud> hud_;
  std::unique_ptr<CoopWhereabouts> whereabouts_;
  std::unique_ptr<CoopBattlesGateway> battles_;
  std::unique_ptr<CoopLeadBattles> leadBattles_;
  std::unique_ptr<CoopTrades> trades_;
  std::unique_ptr<CoopDuels> duels_;
  std::unique_ptr<CoopTraining> training_;
  std::unique_ptr<CoopEvents> events_;
  std::unique_ptr<CoopSync> sync_;
};

} // namespace dwe::app
