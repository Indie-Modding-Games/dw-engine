#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/map_document.hpp>
#include <dwe/core/error.hpp>
#include <dwe/core/log.hpp>
#include <dwe/game/battle/battle.hpp>
#include <dwe/game/battle/player_retreat.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/screens/battle_intro.hpp>
#include <dwe/screens/battle_view.hpp>
#include <dwe/screens/command_menu.hpp>
#include <dwe/screens/command_shout.hpp>
#include <dwe/screens/damage_numbers.hpp>
#include <dwe/screens/death_countdown.hpp>
#include <dwe/screens/enemy_hp_bars.hpp>
#include <dwe/screens/finisher_gauge.hpp>
#include <dwe/screens/partner_bars.hpp>
#include <dwe/screens/stun_signs.hpp>
#include <dwe/session/battle_adapter.hpp>
#include <dwe/session/battle_effects.hpp>
#include <dwe/session/field_items_adapter.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/inventory_adapter.hpp>
#include <dwe/session/session_music.hpp>
#include <dwe/ui/ui.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "battle/BattlePoint.hpp"
#include "battle/screen/BattleScreenSteps.hpp"
#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"

namespace dwe::app {
namespace {

// battle_setup.c: BTL_handleBattleIntro: the player runs back with its animation 3 and stands with
// its animation 1, its battle stance.
constexpr std::uint32_t PlayerRunClip = 3;
constexpr std::uint32_t PlayerStandClip = 1;

game::battle::Facing facingOfYaw(float yaw) {
  const glm::vec3 forward = assets::forwardOfYaw(yaw);
  return {.x = static_cast<std::int32_t>(std::lround(forward.x * game::battle::FacingScale)),
          .z = static_cast<std::int32_t>(std::lround(forward.z * game::battle::FacingScale))};
}

} // namespace

namespace battle_steps {

// BTL_handleBattleIntro: as the banner gathers, the player runs back along the way the field kept
// (map.c: TAMER_WAYPOINT_*) toward the cell it entered the map on (TAMER_START_TILE).
void startRetreat(BattleScreenState& s) {
  s.opening.retreat.reset();
  if (s.desc.scene == nullptr) {
    return;
  }
  const game::field::Field& field = std::as_const(*s.desc.scene).field();
  const game::field::PlayerTrail& trail = field.playerTrail();
  const game::field::CharacterState player = field.player();
  s.opening.retreat.emplace(trail.newestFirst(), trail.start(), battlePointOf(player.position),
                            facingOfYaw(player.yaw), s.fight.battle->rules().timing);
  s.desc.scene->parts().actors.playerSceneClip.playPlayerSceneClip(PlayerRunClip);
  core::logDebug("[port:battle] BTL_handleBattleIntro (battle_setup.c:254): the player runs back "
                 "over {} kept cells; startAnimation(3)",
                 trail.newestFirst().size());
}

// One frame of the banner: the player's step, and once it stops the banner's timer jumps to 198.
void stepRetreat(BattleScreenState& s) {
  if (!s.opening.retreat || !s.opening.retreat->running()) {
    return;
  }
  if (s.opening.retreat->step(s.desc.ground, s.fight.battle->state().partner().position)) {
    core::logDebug("[port:battle] BTL_handleBattleIntro (battle_setup.c:281): the player is back; "
                   "startAnimation(1), the timer jumps to 198");
    standPlayer(s);
    s.opening.intro->playerBack();
  }
  placePlayer(s, s.opening.retreat->position(), s.opening.retreat->facing());
}

// After the banner (battle_setup.c:301-312): a player still running stops and turns to the partner,
// the way back keeps the cells it did not reach, and a flee runs to where it stands.
void endRetreat(BattleScreenState& s) {
  if (!s.opening.retreat) {
    return;
  }
  if (s.opening.retreat->running()) {
    s.opening.retreat->stop(s.fight.battle->state().partner().position);
    standPlayer(s);
    placePlayer(s, s.opening.retreat->position(), s.opening.retreat->facing());
  }
  s.desc.scene->field().playerTrail().keepOldest(
      static_cast<std::int32_t>(s.opening.retreat->wayLeft()));
  s.fight.battle->movePlayer(s.opening.retreat->position());
  s.opening.retreat.reset();
}

// startAnimation(ENTITY_TABLE[0], 1): the player stands in its battle stance, which plays on
// through the fight (the original's battle frame ticks the player's animation as well) while the
// field stands still; the field takes it back when the battle ends (endExit).
void standPlayer(const BattleScreenState& s) {
  s.desc.scene->parts().actors.playerSceneClip.playPlayerSceneClip(PlayerStandClip);
}

void placePlayer(const BattleScreenState& s, game::battle::Point at, game::battle::Facing facing) {
  game::field::Field& field = s.desc.scene->field();
  glm::vec3 position = field.player().position;
  position.x = static_cast<float>(at.x);
  position.z = static_cast<float>(at.z);
  field.placeByScript(field.playerEntity(), position);
  field.turnByScript(
      field.playerEntity(),
      assets::yawOfDirection({static_cast<float>(facing.x), 0.0F, static_cast<float>(facing.z)}));
}

// One battle frame of a flee (battle_tick.c: handleCommands with currentCommand 1): the player's
// run starts on the first frame after the call back, then steps every frame; the fade follows.
void stepEscape(BattleScreenState& s) {
  if (s.desc.scene == nullptr || !s.fight.battle->state().fleeFrames) {
    return;
  }
  if (!s.opening.escape) {
    startEscape(s);
    return;
  }
  s.opening.escape->step();
  placePlayer(s, s.opening.escape->position(), s.opening.escape->facing());
  fadeEscape(s);
}

// handleCommands, command 1 confirmed: startAnimation(3), and on the entry cell (TAMER_START_TILE)
// the player turns to the way out of the map at once: MAP_WARPS' spawn of the exit it came in by
// (CURRENT_EXIT), 3000 units on against the way it faced as it arrived.
void startEscape(BattleScreenState& s) {
  game::field::Field& field = s.desc.scene->field();
  const game::field::PlayerTrail& trail = field.playerTrail();
  const game::field::CharacterState player = field.player();
  const game::battle::BattleRules& rules = s.fight.battle->rules();
  std::optional<game::battle::Point> away;
  if (const std::optional<std::int32_t> exit = s.desc.scene->queries().mapArrival().exit) {
    if (const assets::MapWarp* warp = s.desc.scene->queries().map().warp(*exit)) {
      const assets::SpawnPoint spawn = assets::warpSpawn(*warp);
      away = game::battle::wayOut(battlePointOf(spawn.position), facingOfYaw(spawn.yaw),
                                  rules.ending.fleeWayOut);
    }
  }
  s.opening.escape.emplace(trail.newestFirst(), trail.start(), away, battlePointOf(player.position),
                           facingOfYaw(player.yaw), rules.timing);
  s.opening.escapeShadeFrom.reset();
  s.desc.scene->parts().actors.playerSceneClip.playPlayerSceneClip(PlayerRunClip);
  placePlayer(s, s.opening.escape->position(), s.opening.escape->facing());
  core::logDebug("[port:battle] handleCommands (battle_tick.c:54): the partner is called back; the "
                 "player runs over {} kept cells, startAnimation(3){}",
                 trail.newestFirst().size(), away ? "" : "; no exit taken, no way out to face");
}

// handleCommands: on flee frame 20, with the partner standing, fadeToBlack(0x14): fade.c's fade
// out adds shadeMax / (frames + 1) to the shade the screen held (FADE_PROGRESS) every frame. The
// field keeps the shade until the map change after the battle fades on from it.
void fadeEscape(BattleScreenState& s) {
  const game::battle::EndingRules& ending = s.fight.battle->rules().ending;
  const std::int32_t frame = *s.fight.battle->state().fleeFrames - ending.fleeFadeFrom;
  game::field::Field& field = s.desc.scene->field();
  if (frame <= 0 || (!s.opening.escapeShadeFrom &&
                     (frame != 1 || s.fight.battle->state().partner().defeated()))) {
    return;
  }
  const game::field::TransitionRules& transition = field.rules().transition;
  if (!s.opening.escapeShadeFrom) {
    s.opening.escapeShadeFrom =
        field.shadeNow().value_or(game::field::fadeInShade(transition, transition.fadeInFrames));
    core::logDebug("[port:battle] handleCommands (battle_tick.c:72): flee frame {}: "
                   "fadeToBlack({}) from shade {}",
                   ending.fleeFadeFrom, ending.fleeFadeFrames, *s.opening.escapeShadeFrom);
  }
  const std::int32_t step = transition.shadeMax / (ending.fleeFadeFrames + 1);
  field.holdShade(std::min(transition.shadeMax, *s.opening.escapeShadeFrom + (step * frame)));
}

// The battle is over: the way back keeps the cells the run did not reach.
void endEscape(BattleScreenState& s) {
  if (!s.opening.escape) {
    return;
  }
  if (s.desc.scene != nullptr) {
    s.desc.scene->field().playerTrail().keepOldest(
        static_cast<std::int32_t>(s.opening.escape->wayLeft()));
  }
  s.opening.escape.reset();
  s.opening.escapeShadeFrom.reset();
}

// battle_tick.c: tamerTickBattle: through the fight the player looks at the partner every frame,
// except while the partner is called back.
void facePlayerToPartner(const BattleScreenState& s, game::battle::Point partner) {
  if (s.desc.scene == nullptr ||
      s.fight.battle->state().commands.current == game::battle::Command::Flee) {
    return;
  }
  game::field::Field& field = s.desc.scene->field();
  const glm::vec3 at = field.player().position;
  const glm::vec3 toward{static_cast<float>(partner.x) - at.x, 0.0F,
                         static_cast<float>(partner.z) - at.z};
  if (toward.x == 0.0F && toward.z == 0.0F) {
    return;
  }
  field.turnByScript(field.playerEntity(), assets::yawOfDirection(toward));
}

} // namespace battle_steps
} // namespace dwe::app
