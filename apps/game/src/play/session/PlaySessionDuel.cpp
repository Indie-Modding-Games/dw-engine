// The host's part in a friendly duel between two players (#458;
// apps/docs/architecture/coop-combat.md, "Friendly duels"): an engine addition, the original has no
// online play. coop_duels.hpp asks for it, coop_battles.hpp shares it with the guests.
#include <dwe/core/error.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/session/battle_adapter.hpp>

#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>

#include "play/session/PlaySession.hpp"

namespace dwe::app {

namespace {

game::battle::Point pointOf(glm::vec3 world) {
  return {.x = static_cast<std::int32_t>(std::lround(world.x)),
          .z = static_cast<std::int32_t>(std::lround(world.z))};
}

} // namespace

core::Result<void> PlaySession::startDuelBattle(std::optional<DuelFighter> visitor,
                                                DuelFighter rival) {
  const game::field::Field& field = scene_->field();
  const auto body = visitor ? field.player(visitor->owner) : std::optional{field.player()};
  const auto partner = visitor ? field.partner(visitor->owner) : std::optional{field.partner()};
  const auto rivalPartner = field.partner(rival.owner);
  if (!body || !partner || !rivalPartner) {
    return core::fail("a duelist or its partner is not in this field");
  }
  session::BattleRequest request;
  request.map = field.mapId();
  request.tamer = pointOf(body->position);
  request.partner = pointOf(partner->position);
  request.kind = game::battle::BattleKind::Versus;
  request.timeLimit = game::coop::DuelSeconds;
  request.duel = session::BattleDuel{.rival = std::move(rival.partner),
                                     .position = pointOf(rivalPartner->position),
                                     .owner = static_cast<std::uint8_t>(rival.owner)};
  if (visitor) {
    request.visitor = std::move(visitor->partner);
    scene_->setBattlePartner(visitor->owner);
    battleScreen_.coop().setVisitorOwner(visitor->owner);
  }
  battleScreen_.coop().setCoopAllies({});
  auto started = battleScreen_.start(std::move(request), {}, false);
  if (!started) {
    scene_->setBattlePartner(std::nullopt);
  }
  return started;
}

} // namespace dwe::app
