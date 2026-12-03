#include <dwe/assets/digimon_table.hpp>
#include <dwe/core/error.hpp>
#include <dwe/game/battle/battle.hpp>
#include <dwe/game/battle/items.hpp>
#include <dwe/game/battle/player_retreat.hpp>
#include <dwe/game/coop/protocol.hpp>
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

#include "battle/screen/BattleScreenSteps.hpp"
#include "field_scene.hpp"

// The player's throw in battle and the item on its way to the partner (main.c: startThrowingItem,
// addThrownItem, tickThrownItem, renderThrownItem).
namespace dwe::app {
namespace {

// main.c: startThrowingItem: startAnimation(ENTITY_TABLE[0], 6), the player's throw.
constexpr std::uint32_t PlayerThrowClip = 6;
// main.c: addThrownItem, tickThrownItem: the item sits on the player's node 9 (posData[9]) until it
// leaves the hand.
constexpr std::uint32_t ThrowHandNode = 9;
constexpr std::int32_t LandedThrowFrames = 20;

} // namespace

namespace battle_steps {

void startThrow(BattleScreenState& s, assets::ItemHandle item, game::battle::FighterId thrower,
                std::optional<game::coop::PlayerId> hand) {
  if (s.desc.scene == nullptr) {
    return;
  }
  if (!hand) {
    s.desc.scene->playPlayerSceneClip(PlayerThrowClip);
    s.throws.playerThrowing = true;
  } else if (s.desc.scene->playCoopPlayerClip(*hand, PlayerThrowClip) &&
             !std::ranges::contains(s.throws.coopThrowing, *hand)) {
    // Co-op: the other player's body throws on this game as this player's own does.
    s.throws.coopThrowing.push_back(*hand);
  }
  const assets::ItemEntry& entry = s.desc.inventory->items().at(item);
  const std::optional<assets::ItemEntry::Icon> icon = entry.icon();
  if (!icon) {
    return;
  }
  s.throws.thrown = BattleThrownSprite{.icon = icon->cell,
                                       .palette = icon->palette,
                                       .flight = {},
                                       .thrower = thrower,
                                       .hand = hand,
                                       .serial = ++s.throws.throwSerial,
                                       .item = entry.id,
                                       .target = std::nullopt};
  holdThrown(s);
  showThrown(s);
}

void stepThrow(BattleScreenState& s) {
  if (s.desc.scene == nullptr) {
    return;
  }
  // The throw's clip played through: back to the battle stance.
  if (s.throws.playerThrowing && s.desc.scene->playerClipPlayedThrough()) {
    s.throws.playerThrowing = false;
    standPlayer(s);
  }
  std::erase_if(s.throws.coopThrowing, [&s](game::coop::PlayerId id) {
    if (!s.desc.scene->coopPlayerClipPlayedThrough(id)) {
      return false;
    }
    static_cast<void>(s.desc.scene->playCoopPlayerClip(id, std::nullopt));
    return true;
  });
  for (BattleLandedThrow& landed : s.throws.landedThrows) {
    --landed.framesLeft;
  }
  std::erase_if(s.throws.landedThrows,
                [](const BattleLandedThrow& landed) { return landed.framesLeft <= 0; });
  // main.c: tickThrownItem: once the item reached the partner, removeTamerItem drops it
  // (TAMER_ITEM back to 0xFF).
  if (!s.throws.thrown || !s.fight.battle ||
      !s.fight.battle->thrownItemOf(s.throws.thrown->thrower)) {
    if (s.throws.thrown && s.fight.battle && s.throws.thrown->target) {
      s.throws.landedThrows.push_back(
          {.thrown = {.serial = s.throws.thrown->serial,
                      .thrower = s.throws.thrown->hand.value_or(game::coop::HostPlayerId),
                      .item = s.throws.thrown->item,
                      .stage = game::coop::BattleThrowStage::Landed,
                      .x = 0,
                      .z = 0,
                      .height = 0,
                      .target = static_cast<std::uint8_t>(*s.throws.thrown->target)},
           .framesLeft = LandedThrowFrames});
    }
    s.throws.thrown.reset();
    showThrown(s);
    return;
  }
  const game::battle::FighterId target =
      s.fight.battle->thrownItemOf(s.throws.thrown->thrower)->target;
  s.throws.thrown->target = target;
  const std::optional<std::int32_t> frame =
      s.fight.battle->thrownItemFlightFrame(s.throws.thrown->thrower);
  if (frame && s.throws.thrown->flight) {
    s.throws.thrown->flight = game::battle::stepItemFlight(
        *s.throws.thrown->flight, s.fight.battle->state().fighters.at(target).position, *frame);
  } else {
    holdThrown(s);
  }
  showThrown(s);
}

void holdThrown(BattleScreenState& s) {
  // addThrownItem, tickThrownItem: in the hand the item follows the node.
  if (!s.throws.thrown) {
    return;
  }
  const std::optional<glm::vec3> hand =
      s.throws.thrown->hand ? s.desc.scene->coopPlayerNodePoint(*s.throws.thrown->hand,
                                                                ThrowHandNode, glm::vec3{0.0F})
                            : s.desc.scene->playerNodePoint(ThrowHandNode, glm::vec3{0.0F});
  if (!hand) {
    return;
  }
  s.throws.thrown->flight =
      game::battle::ItemFlight{.point = {.x = static_cast<std::int32_t>(std::lround(hand->x)),
                                         .z = static_cast<std::int32_t>(std::lround(hand->z))},
                               .height = static_cast<std::int32_t>(std::lround(hand->y))};
}

void showThrown(const BattleScreenState& s) {
  if (!s.throws.thrown || !s.throws.thrown->flight) {
    s.desc.scene->setFlyingItem(std::nullopt);
    return;
  }
  const game::battle::ItemFlight& flight = *s.throws.thrown->flight;
  s.desc.scene->setFlyingItem(FlyingItemSprite{.position = {static_cast<float>(flight.point.x),
                                                            static_cast<float>(flight.height),
                                                            static_cast<float>(flight.point.z)},
                                               .icon = s.throws.thrown->icon,
                                               .palette = s.throws.thrown->palette});
}

std::vector<game::coop::BattleThrow> coopThrows(const BattleScreenState& s) {
  std::vector<game::coop::BattleThrow> throws;
  for (const BattleLandedThrow& landed : s.throws.landedThrows) {
    if (throws.size() + 1 < game::coop::MaxBattleThrows) {
      throws.push_back(landed.thrown);
    }
  }
  if (s.throws.thrown && !s.throws.thrown->item.empty()) {
    game::coop::BattleThrow shown{
        .serial = s.throws.thrown->serial,
        .thrower = s.throws.thrown->hand.value_or(game::coop::HostPlayerId),
        .item = s.throws.thrown->item,
        .stage = game::coop::BattleThrowStage::Hand,
        .x = 0,
        .z = 0,
        .height = 0,
        .target =
            static_cast<std::uint8_t>(s.throws.thrown->target.value_or(game::battle::PartnerId))};
    if (s.throws.thrown->flight && s.fight.battle &&
        s.fight.battle->thrownItemFlightFrame(s.throws.thrown->thrower)) {
      shown.stage = game::coop::BattleThrowStage::Flight;
      shown.x = s.throws.thrown->flight->point.x;
      shown.z = s.throws.thrown->flight->point.z;
      shown.height = s.throws.thrown->flight->height;
    }
    throws.push_back(std::move(shown));
  }
  return throws;
}

// The battle's end drops a thrown item still on its way (item.c: removeTamerItem).
void endThrow(BattleScreenState& s) {
  s.throws.thrown.reset();
  s.throws.landedThrows.clear();
  s.throws.playerThrowing = false;
  if (s.desc.scene != nullptr) {
    s.desc.scene->setFlyingItem(std::nullopt);
    for (const game::coop::PlayerId id : s.throws.coopThrowing) {
      static_cast<void>(s.desc.scene->playCoopPlayerClip(id, std::nullopt));
    }
  }
  s.throws.coopThrowing.clear();
}

} // namespace battle_steps
} // namespace dwe::app
