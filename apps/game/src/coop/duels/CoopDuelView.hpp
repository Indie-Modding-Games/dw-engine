#pragma once

#include <CoopDuel.hpp>
#include <CoopProtocol.hpp>

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace dwe::app {

// What a player's own game knows of whether it can duel now (coop_duels.hpp).
struct DuelMoment {
  // Its partner's species is missing or different in another game of the session.
  bool apart = false;
  bool battling = false;
  bool asleep = false;
  bool partnerReborn = false;
  // A menu, a dialog, a scene, a script, a training course or a map change.
  bool busy = false;
};
[[nodiscard]] constexpr game::coop::DuelBlock duelBlockOf(const DuelMoment& at) {
  using game::coop::DuelBlock;
  if (at.apart) {
    return DuelBlock::Species;
  }
  if (at.battling) {
    return DuelBlock::Battling;
  }
  if (at.asleep) {
    return DuelBlock::Asleep;
  }
  if (at.partnerReborn) {
    return DuelBlock::Reborn;
  }
  return at.busy ? DuelBlock::Busy : DuelBlock::None;
}
// The reason a decline or a closed duel gives for a block.
[[nodiscard]] game::coop::DuelOutcome duelOutcomeOf(game::coop::DuelBlock block);

// The text key of a closed duel's notice (content/.../localization/<lang>/coop_duel.yaml): `self`
// when the outcome is about this player (`by`), `watching` for the host that only watched it.
[[nodiscard]] std::string duelNoticeKey(game::coop::DuelOutcome outcome, bool self, bool watching);

// The seconds a challenge has left to be answered, `ticks` after it reached this player.
[[nodiscard]] constexpr std::uint16_t duelSecondsLeft(std::uint64_t ticks) {
  const std::uint64_t gone = ticks / 60;
  return gone >= game::coop::DuelAskSeconds
             ? std::uint16_t{0}
             : static_cast<std::uint16_t>(game::coop::DuelAskSeconds - gone);
}

// How near another player or its partner must stand to be challenged, in world units (three
// collision cells).
inline constexpr float DuelReach = 300.0F;

// Another player of the field as the challenge reads it: where it and its partner are drawn.
struct DuelCandidate {
  game::coop::PlayerId player = game::coop::HostPlayerId;
  std::optional<glm::vec3> body;
  std::optional<glm::vec3> partner;
};
// The nearest of `others` whose body or partner stands within DuelReach of `self`.
[[nodiscard]] std::optional<game::coop::PlayerId>
nearestDuelist(glm::vec3 self, std::span<const DuelCandidate> others);

} // namespace dwe::app
