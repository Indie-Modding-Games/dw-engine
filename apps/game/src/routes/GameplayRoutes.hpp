#pragma once

#include <CommandId.hpp>
#include <CommandRouter.hpp>
#include <OptionalPort.hpp>
#include <dwe/core/error.hpp>

#include <memory>
#include <string_view>

#include "battle/BattleBagPort.hpp"
#include "battle/BattleFightCommands.hpp"
#include "routes/CommandPort.hpp"
#include "routes/ForwardingController.hpp"

namespace dwe::app {

struct CoopLobbyRoutes {
  static constexpr std::string_view Name = "coop_lobby";
};
struct OnlineRoomsRoutes {
  static constexpr std::string_view Name = "online_rooms";
};
struct CoopPlayRoutes {
  static constexpr std::string_view Name = "coop_play";
};
struct VersusRoutes {
  static constexpr std::string_view Name = "versus";
};
struct BattleRoutes {
  static constexpr std::string_view Name = "battle";
};

using Cmd = contract::CommandId;

// The title's co-op room (CoopScreen through CoopRooms).
using CoopLobbyController =
    ForwardingController<CoopLobbyRoutes, Cmd::CoopOpen, Cmd::CoopHost, Cmd::CoopJoin,
                         Cmd::CoopConnect, Cmd::CoopReady, Cmd::CoopStart, Cmd::CoopClose>;
// The online rooms' screens (OnlineRooms through CoopRooms).
using OnlineRoomsController =
    ForwardingController<OnlineRoomsRoutes, Cmd::OnlineOpen, Cmd::OnlineClose, Cmd::OnlineRefresh,
                         Cmd::OnlineField, Cmd::OnlineProfileName, Cmd::OnlineProfileSave,
                         Cmd::OnlineProfileIcon, Cmd::OnlineProfileRelay, Cmd::OnlineRetry,
                         Cmd::OnlineFilter, Cmd::OnlineCode, Cmd::OnlineJoin, Cmd::OnlineJoinCode,
                         Cmd::OnlineQuick, Cmd::OnlineOpenToJoin, Cmd::OnlineCoopRoam,
                         Cmd::OnlineMode, Cmd::OnlineLeave, Cmd::OnlineSample, Cmd::OnlineDismiss>;
// What a co-op game shares while it plays: the followed battle, the trades and the duels.
using CoopPlayController =
    ForwardingController<CoopPlayRoutes, Cmd::CoopBattleOrder, Cmd::CoopBattleCheer,
                         Cmd::CoopBattleItem, Cmd::CoopBattleTarget, Cmd::CoopBattleClose,
                         Cmd::CoopTradeAdd, Cmd::CoopTradeAnswer, Cmd::CoopTradeCancel,
                         Cmd::CoopTradeConfirm, Cmd::CoopTradeTake, Cmd::CoopDuelChallenge,
                         Cmd::CoopDuelAnswer, Cmd::CoopDuelCancel>;
// The online versus, from the title.
using VersusController = ForwardingController<VersusRoutes, Cmd::Versus, Cmd::VersusAction>;
// The battle document: the watched co-op battle's, else the play's own.
using BattleController =
    ForwardingController<BattleRoutes, Cmd::BattleCommand, Cmd::BattleCharge, Cmd::BattleBagOpen,
                         Cmd::BattleBagClose, Cmd::BattleThrow, Cmd::BattleClose,
                         Cmd::BattleEndCount, Cmd::BattleEndCounted>;

// The bag_use route's view of the battles, which stays put while the battle it asks is bound.
class BattleBagRelay final : public BattleBagPort {
public:
  void bind(BattleBagPort* port) { port_ = modules::OptionalPort<BattleBagPort>::of(port); }
  [[nodiscard]] bool takesBagUse() const override { return port_->takesBagUse(); }
  void useInBattle(const ui::UiValue& value) override { port_->useInBattle(value); }

private:
  modules::OptionalPort<BattleBagPort> port_;
};

// The routes of the co-op, online, versus and battle commands. The composition adds them to the
// router at once; the run binds each port once its part exists (a nullptr unbinds it), so a run
// without co-op or versus routes their commands to nothing.
class GameplayRoutes {
public:
  struct Ports {
    CommandPort* coopLobby = nullptr;
    CommandPort* onlineRooms = nullptr;
    CommandPort* coopPlay = nullptr;
    CommandPort* versus = nullptr;
    CommandPort* battle = nullptr;
    BattleBagPort* battleBag = nullptr;
  };

  [[nodiscard]] core::Result<void> addTo(routing::CommandRouter& router);
  void bind(const Ports& ports);
  // Keeps the run's battle commands and binds the battle and the bag use to them (nullptr unbinds).
  void bindBattle(std::unique_ptr<BattleFightCommands> battle);
  [[nodiscard]] BattleBagPort& battleBag() { return bag_; }

private:
  CoopLobbyController coopLobby_;
  OnlineRoomsController onlineRooms_;
  CoopPlayController coopPlay_;
  VersusController versus_;
  BattleController battle_;
  BattleBagRelay bag_;
  std::unique_ptr<BattleFightCommands> ownedBattle_;
};

} // namespace dwe::app
