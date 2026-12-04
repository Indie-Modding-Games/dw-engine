#pragma once

#include <CommandId.hpp>
#include <RouteTable.hpp>
#include <dwe/ui/ui.hpp>

#include <functional>
#include <string_view>
#include <tuple>
#include <utility>

#include "coop/lobby/CoopLobbyEvents.hpp"
#include "flow/title/TitleScreen.hpp"
#include "net/CoopContext.hpp"

namespace dwe::app {

// The co-op lobby's and the online rooms' commands from the title, which the rooms always take
// (CoopRooms): the online screens' rooms (OnlineRooms) take them first, the co-op lobby's own
// routes (CoopLobbyCommands) what they leave. A room that asks for a save opens the title's slots.
class CoopRoomCommands {
  template <contract::CommandId... Ids>
  static constexpr auto roomRoutes() {
    return routing::commands(routing::on<Ids>(&CoopRoomCommands::room<Ids>)...);
  }

public:
  static constexpr std::string_view Name = "coop_rooms";

  struct Deps {
    TitleScreen& title;
    CoopContext& context;
    // Keeps a profile the online screens changed (the settings and the rooms' links).
    std::function<void()> keepProfile;
  };

  explicit CoopRoomCommands(Deps deps) : deps_{std::move(deps)} {}

  static constexpr auto routes() {
    using enum contract::CommandId;
    return std::tuple_cat(
        roomRoutes<CoopOpen, CoopHost, CoopJoin, CoopConnect, CoopReady, CoopStart, CoopClose>(),
        roomRoutes<OnlineOpen, OnlineRefresh, OnlineField, OnlineProfileName, OnlineProfileSave,
                   OnlineProfileIcon, OnlineProfileRelay, OnlineRetry, OnlineFilter, OnlineCode,
                   OnlineJoin, OnlineJoinCode, OnlineQuick, OnlineOpenToJoin, OnlineCoopRoam,
                   OnlineMode, OnlineLeave, OnlineSample, OnlineDismiss>(),
        routing::commands(routing::on<OnlineClose>(&CoopRoomCommands::closeOnline)));
  }

  template <contract::CommandId Id>
  void room(const ui::UiValue& value) {
    run(Id, value);
  }
  // Back from the online screens to the title's menu, on its multiplayer entry.
  void closeOnline(const ui::UiValue& value);
  // The lobby's asks to go on to the title's save choice, read after each command, and the host's
  // room choices, saved as the settings at once.
  void onEvent(const CoopHostStartAsked& /*asked*/) { continueAsked_ = true; }
  void onEvent(const CoopGuestProfileAsked& /*asked*/) { continueAsked_ = true; }
  void onEvent(const CoopOpenToJoinChanged& changed);
  void onEvent(const CoopRoamChanged& changed);

private:
  void run(contract::CommandId id, const ui::UiValue& value);
  // Whether the online screens took the command.
  bool online(contract::CommandId id, const ui::UiValue& value);
  void afterOnline(bool closing);
  void startIfAsked();

  Deps deps_;
  bool continueAsked_ = false;
};

} // namespace dwe::app
