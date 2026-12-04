#pragma once

#include <CommandId.hpp>
#include <RouteTable.hpp>

#include <string_view>

#include "coop/lobby/CoopLobbyState.hpp"
#include "routes/CommandValues.hpp"

namespace dwe::app {

// The co-op lobby's commands (CoopScreen::commands): open the room, host it (public when true) or
// join one, connect to the code typed, mark this guest ready, start the game and close the room;
// and the host's room options the rooms screens set (OnlineCoopRoom).
class CoopLobbyCommands {
public:
  static constexpr std::string_view Name = "coop_screen";

  explicit CoopLobbyCommands(CoopLobbyState& state) : s_{&state} {}

  static constexpr auto routes() {
    using contract::CommandId;
    using routing::on;
    using Self = CoopLobbyCommands;
    return routing::commands(
        on<CommandId::CoopOpen>(&Self::open),
        on<CommandId::CoopHost>(&Self::host, routing::as<FlagValue>),
        on<CommandId::CoopJoin>(&Self::join), on<CommandId::CoopConnect>(&Self::connect),
        on<CommandId::CoopReady>(&Self::ready), on<CommandId::CoopStart>(&Self::start),
        on<CommandId::CoopClose>(&Self::close));
  }

  void open();
  // A host or a join intent opens the lobby itself: the title script sends coop_open when it
  // reveals the view, but input can reach the command queue first (after restoring the view).
  void host(bool listed);
  void join();
  void connect();
  // A guest's ready asks for the save it brings; once ready, it takes the mark back.
  void ready();
  void start();
  // A connected room stays up while the player loads a save; an unfinished one closes.
  void close();
  // The host's choices: whether its game, once under way, takes new players (#356), and where
  // the players may go (together or free, before the game starts: #450).
  void openToJoin(bool open);
  void pickRoam(std::string_view name);

private:
  CoopLobbyState* s_;
};

} // namespace dwe::app
