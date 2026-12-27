#pragma once

#include <CoopDuel.hpp>
#include <CoopProtocol.hpp>
#include <Ui.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace dwe::app {

class HostBattles;
class PlaySession;

enum class CoopDuelRole : std::uint8_t { None, Host, Guest };

// A notice for the co-op HUD: its text key and the player it names.
struct CoopDuelNotice {
  std::string key;
  game::coop::PlayerId player = game::coop::HostPlayerId;
};

// The duel between two guests the host's game runs and only watches.
struct SpectatedDuel {
  std::uint32_t duel = 0;
  std::array<game::coop::PlayerId, 2> players{};
};

// What CoopDuels keeps between ticks (CoopDuels.cpp).
struct CoopDuelState {
  ui::Ui* ui = nullptr;
  HostBattles* battles = nullptr;
  PlaySession* play = nullptr;
  CoopDuelRole role = CoopDuelRole::None;
  game::coop::DuelBroker broker;
  std::vector<game::coop::DuelPlace> world;
  std::string arena;
  std::uint64_t ticks = 0;
  std::optional<game::coop::DuelParty> party;
  std::vector<game::coop::Message> ownOut;
  std::vector<game::coop::DuelMail> outbox;
  std::optional<CoopDuelNotice> notice;
  // The other player of the menu, of the last challenge on screen, and when this player's
  // challenge to answer reached it.
  std::optional<game::coop::PlayerId> menuWith;
  std::optional<game::coop::PlayerId> lastOther;
  std::optional<std::pair<std::uint32_t, std::uint64_t>> invitedAt;
  std::optional<SpectatedDuel> spectated;
  std::optional<bool> documentCaptures;
  // Whether this player's duel fought on the last tick: one that went then is its win.
  bool wasFighting = false;
  bool pressed = false;
  // Its partner's species is not alike in every game of the session.
  bool apart = false;
};

} // namespace dwe::app
