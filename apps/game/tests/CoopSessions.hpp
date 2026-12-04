#pragma once

#include <EventBus.hpp>
#include <dwe/game/save/settings.hpp>
#include <dwe/game/save/storage.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/inventory_adapter.hpp>
#include <dwe/ui/ui.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "CoopLoopbackRoom.hpp"
#include "coop/bridge/CoopGameplayBridge.hpp"
#include "coop/lobby/CoopGuestReturn.hpp"
#include "coop/lobby/CoopLobbyEvents.hpp"
#include "coop/lobby/CoopScreen.hpp"
#include "session_fixture.hpp"

// A co-op room of two windowless games in one process (no window, no disc): each game is a
// GameSession over the test packs, the lobby is the game's own CoopScreen over loopback links, and
// the steps between them are runGame's (game.cpp): the start, the guest's trip home and its return.
namespace dwe::app::test {

// One game without a window: a session over the test packs with the evolution and the bag.
class WindowlessGame {
public:
  static std::unique_ptr<WindowlessGame> started(const session::testing::TestPacks& packs,
                                                 game::save::SaveStorage* storage,
                                                 std::uint64_t seed);
  // A game on the save the lobby made (the host's world with the guest's own sections).
  static std::unique_ptr<WindowlessGame> loaded(const session::testing::TestPacks& packs,
                                                std::string_view saveText);

  [[nodiscard]] session::GameSession& session() { return *session_; }
  [[nodiscard]] session::InventoryAdapter& inventory() { return *inventory_; }
  [[nodiscard]] game::inventory::Inventory& bag() { return inventory_->inventory(); }
  [[nodiscard]] std::string saveText() const;
  // The player stands on `map`, as a game saved on the field left it.
  void standOn(std::string_view map);

private:
  WindowlessGame(const session::testing::TestPacks& packs, game::save::SaveStorage* storage,
                 std::uint64_t seed);

  std::unique_ptr<session::GameSession> session_;
  session::InventoryAdapter* inventory_ = nullptr;
};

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
struct CoopGuestSide {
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
  CoopSessions();

  // The host opens the room, the guest joins with its home save, the host starts: both play.
  void start();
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
  [[nodiscard]] CoopGuestSide& guest() { return guest_; }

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
  CoopGuestSide guest_;
};

} // namespace dwe::app::test
