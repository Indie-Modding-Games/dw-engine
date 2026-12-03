#pragma once

#include <dwe/game/coop/protocol.hpp>
#include <dwe/ui/ui.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "coop/battles/BattleRole.hpp"
#include "coop/battles/GuestBattles.hpp"
#include "coop/battles/HostBattles.hpp"

namespace dwe::app {

// A coop_fell script command: a player's partner falls in the running battle.
inline constexpr std::string_view CoopFellCommand = "coop_fell";

// The co-op battles of a played game (apps/docs/architecture/multiplayer.md, §6 decision 3;
// coop-combat.md): the shared world runs one battle at a time on one game. This game either runs
// the battles (HostBattles: the host, a map's lead, or a game alone) or follows those another game
// runs (GuestBattles); the caller says which each tick. Both sides stay, so a guest that becomes
// its map's lead keeps what it followed until the next tick drops it.
class CoopBattlesGateway {
public:
  explicit CoopBattlesGateway(ui::Ui& ui) : guest_{ui} {}

  // Once per tick after the game's tick. `here` lists the players on this game's map by the
  // session's presence query (coopPlayerHere).
  // The host, or a map's lead: it runs the battles and answers the guests over `peers`.
  void serve(PlaySession& play, std::span<const CoopBattlePeer> peers,
             std::span<const game::coop::PlayerId> here);
  // A game with no link: it runs its own battles; the bookkeeping still runs so a battle the
  // guests left ends cleanly.
  void playAlone(PlaySession& play, std::span<const game::coop::PlayerId> here);
  // A guest: it follows the battles of the game at the front of `peers` (the host, or its map's
  // lead), or plays alone while it has none. `labelOf` names a player on its document.
  void follow(PlaySession& play, std::span<const CoopBattlePeer> peers, game::coop::PlayerId self,
              std::span<const game::coop::PlayerId> here, const CoopBattleLabelOf& labelOf);

  [[nodiscard]] HostBattles& host() { return host_; }
  [[nodiscard]] GuestBattles& guest() { return guest_; }
  // Guest `guest`'s link went: its partner fights on alone and nothing is sent back.
  void guestLeft(game::coop::PlayerId guest) { host_.guestLeft(guest, play_); }
  // The enemies of a battle this game ran on its map, once: a guest's asked battle the host let
  // run here, or one it ran as its map's lead.
  [[nodiscard]] std::optional<std::vector<std::int16_t>> takeEnemiesRunHere();
  [[nodiscard]] std::optional<std::string_view> takeNotice();
  void reset();

private:
  void enter(PlaySession& play);
  void runHere(PlaySession& play, std::span<const CoopBattlePeer> peers,
               std::span<const game::coop::PlayerId> here, bool holds);

  HostBattles host_;
  GuestBattles guest_;
  PlaySession* play_ = nullptr;
  std::uint64_t ticks_ = 0;
  std::optional<std::string_view> notice_;
};

} // namespace dwe::app
