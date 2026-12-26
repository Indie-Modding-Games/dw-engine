#pragma once

#include <EventBus.hpp>
#include <SaveSettings.hpp>
#include <SaveStorage.hpp>
#include <Ui.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "CoopLoopbackRoom.hpp"
#include "WindowlessGame.hpp"
#include "coop/bridge/CoopGameplayBridge.hpp"
#include "coop/lobby/CoopGuestReturn.hpp"
#include "coop/lobby/CoopLobbyEvents.hpp"
#include "coop/lobby/CoopScreen.hpp"

// A co-op room of two windowless games in one process (no window, no disc): each game is a
// GameSession over the test packs, the lobby is the game's own CoopScreen over loopback links, and
// the steps between them are runGame's (game.cpp): the start, the guest's trip home and its return.
namespace dwe::app::test {

inline constexpr game::save::SlotId GuestHomeSlot{.kind = game::save::SlotKind::Manual, .index = 3};

// The host's machine: its lobby, its game and its bridge to the guest while they play.
struct CoopHostSide {
  modules::EventBus events;
  std::unique_ptr<CoopScreen> lobby;
  std::unique_ptr<WindowlessGame> game;
  NetworkFieldController guestCommands;
  std::unique_ptr<CoopGameplayBridge> bridge;
  std::uint64_t bridged = 0;
};

// The guest's machine: its lobby, its own game at home and the host's world it plays, the trip
// that takes its partner and bag home, and its bridge to the host while it plays.
struct SessionsGuestSide {
  // The host's world its lobby got (CoopHostWorldArrived), until its game starts on it.
  void onEvent(const CoopHostWorldArrived& arrived) { hostWorld = arrived.saveText; }

  modules::EventBus events;
  std::optional<std::string> hostWorld;
  std::unique_ptr<CoopScreen> lobby;
  game::save::MemorySaveStorage home;
  std::unique_ptr<WindowlessGame> atHome;
  std::unique_ptr<WindowlessGame> game;
  CoopGuestHome trip;
  NetworkFieldController hostCommands;
  std::unique_ptr<CoopGameplayBridge> bridge;
  std::uint64_t bridged = 0;
  // The loopback network its link runs over now.
  std::optional<std::size_t> route;

  [[nodiscard]] game::coop::PlayerId id() const;
  [[nodiscard]] std::uint64_t seatKey() const;
};

// The host and one guest of a room of four.
class CoopSessions {
public:
  // With the species each player installed.
  explicit CoopSessions(net::ContentPrints hostSpecies = {}, net::ContentPrints guestSpecies = {});

  // The host opens the room, the guest joins with its home save, the host starts: both play.
  void start();
  // Its two halves: up to the guest being ready, and from the host's save on.
  void gather();
  void play();
  // `ticks` frames of both machines: the network, the lobbies, the host's world clock and the
  // bridges.
  void run(int ticks, net::Millis step = net::Millis{10});
  // The guest's route goes silent: both links fail, its partner and bag go home, its game ends.
  // The code of the room it dropped from.
  std::string dropGuest();
  // The guest goes back to the room it dropped from with the save it took home, and the host sends
  // it its world as it is now.
  void rejoinGuest(std::string_view code);

  [[nodiscard]] CoopHostSide& host() { return host_; }
  [[nodiscard]] SessionsGuestSide& guest() { return guest_; }

private:
  // Runs until `done` holds, at most `limit` frames of `step`; whether it did.
  bool runUntil(const std::function<bool()>& done, int limit, net::Millis step = net::Millis{10});
  // The guest's game starts on the host's world the lobby brought, as runGame starts it.
  void takeGuestGame();

  session::testing::TestPacks packs_;
  game::save::SaveSettings saveSettings_;
  std::unique_ptr<ui::Ui> ui_;
  LoopbackSeats seats_;
  CoopHostSide host_;
  SessionsGuestSide guest_;
};

} // namespace dwe::app::test
