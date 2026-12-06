#pragma once

#include <CoopProtocol.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dwe::game::coop {

// A guest's word to the host's battles: the ask its map script started, waiting for the host's
// answer, and the offer of its partner for the host's own battles.
class BattleAsks {
public:
  // An ask for the battle the guest's map script started, to send to the host; the guest waits
  // for the answer (a begin or a refusal).
  BattleAsk ask(std::string mapId, std::vector<std::int16_t> enemyNpcs, bool fixedFight,
                bool predefined, BattleFighterProfile fighter);
  [[nodiscard]] std::optional<std::uint32_t> pendingAsk() const { return pending_; }
  void receive(const BattleRefused& refused);
  // Once: the guest's ask the host refused.
  [[nodiscard]] std::optional<BattleRefused> takeRefused();
  // The offer of this guest's partner for the host's battles to send, when it changed since the
  // last one sent (`available` with its fighter, and whether its partner dies); none when not.
  [[nodiscard]] std::optional<BattleOffer> offer(bool available, BattleFighterProfile fighter,
                                                 bool partnerDying = false);

protected:
  // A battle began for ask `ask`: it no longer waits.
  void answered(std::uint32_t ask);
  // The host is gone: the ask that waited, if any; the offer and the refusal go too.
  std::optional<std::uint32_t> dropAsks();

private:
  std::uint32_t nextAsk_ = 1;
  std::optional<BattleOffer> offered_;
  std::optional<std::uint32_t> pending_;
  std::optional<BattleRefused> refused_;
};

} // namespace dwe::game::coop
