#include <Battle.hpp>
#include <BattleAdapter.hpp>
#include <BattleEffects.hpp>
#include <BattleIntro.hpp>
#include <BattleItems.hpp>
#include <BattleView.hpp>
#include <CommandShout.hpp>
#include <CoopProtocol.hpp>
#include <CoreError.hpp>
#include <DamageNumbers.hpp>
#include <DigimonTable.hpp>
#include <FieldFeature.hpp>
#include <FieldItemsAdapter.hpp>
#include <FieldParts.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <PlayerRetreat.hpp>
#include <ScreensCommandMenu.hpp>
#include <ScreensDeathCountdown.hpp>
#include <ScreensEnemyHpBars.hpp>
#include <ScreensFinisherGauge.hpp>
#include <ScreensPartnerBars.hpp>
#include <ScreensStunSigns.hpp>
#include <SessionMusic.hpp>
#include <Ui.hpp>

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

// The player's throw in battle and the item on its way to the partner (main.c: startThrowingItem,
// addThrownItem, tickThrownItem, renderThrownItem).
namespace dwe::app {
namespace {

// main.c: startThrowingItem: startAnimation(ENTITY_TABLE[0], 6), the player's throw.
constexpr std::uint32_t BattlePlayerThrowClip = 6;
// main.c: addThrownItem, tickThrownItem: the item sits on the player's node 9 (posData[9]) until it
// leaves the hand.
constexpr std::uint32_t BattleThrowHandNode = 9;
constexpr std::int32_t LandedThrowFrames = 20;

// The thrown item as the other player's game draws it, in its hand until a stage says otherwise.
game::coop::BattleThrow coopThrowOf(const BattleThrownSprite& thrown,
                                    game::coop::BattleThrowStage stage) {
  return {.serial = thrown.serial,
          .thrower = thrown.hand.value_or(game::coop::HostPlayerId),
          .item = thrown.item,
          .stage = stage,
          .x = 0,
          .z = 0,
          .height = 0,
          .target = static_cast<std::uint8_t>(thrown.target.value_or(game::battle::PartnerId))};
}

} // namespace

namespace battle_steps {

void startThrow(BattleScreenState& s, assets::ItemHandle item, game::battle::FighterId thrower,
                std::optional<game::coop::PlayerId> hand) {
  if (s.desc.scene == nullptr) {
    return;
  }
  if (!hand) {
    s.desc.scene->parts().actors.playerSceneClip.playPlayerSceneClip(BattlePlayerThrowClip);
    s.throws.playerThrowing = true;
  } else if (s.desc.scene->parts().coop.coopBodies.playCoopPlayerClip(*hand,
                                                                      BattlePlayerThrowClip) &&
             !std::ranges::contains(s.throws.coopThrowing, *hand)) {
    // Co-op: the other player's body throws on this game as this player's own does.
    s.throws.coopThrowing.push_back(*hand);
  }
  const assets::ItemEntry& entry = s.desc.inventory->items().at(item);
  const std::optional<assets::ItemEntry::Icon> icon = entry.icon();
  if (!icon) {
    return;
  }
  std::erase_if(s.throws.thrown,
                [thrower](const BattleThrownSprite& held) { return held.thrower == thrower; });
  BattleThrownSprite& thrown =
      s.throws.thrown.emplace_back(BattleThrownSprite{.icon = icon->cell,
                                                      .palette = icon->palette,
                                                      .flight = {},
                                                      .thrower = thrower,
                                                      .hand = hand,
                                                      .serial = ++s.throws.throwSerial,
                                                      .item = entry.id,
                                                      .target = std::nullopt});
  holdThrown(s, thrown);
  showThrown(s);
}

void stepThrow(BattleScreenState& s) {
  if (s.desc.scene == nullptr) {
    return;
  }
  // The throw's clip played through: back to the battle stance.
  if (s.throws.playerThrowing &&
      s.desc.scene->parts().actors.playerSceneClip.playerClipPlayedThrough()) {
    s.throws.playerThrowing = false;
    standPlayer(s);
  }
  std::erase_if(s.throws.coopThrowing, [&s](game::coop::PlayerId id) {
    if (!s.desc.scene->parts().coop.coopBodies.coopPlayerClipPlayedThrough(id)) {
      return false;
    }
    static_cast<void>(s.desc.scene->parts().coop.coopBodies.playCoopPlayerClip(id, std::nullopt));
    return true;
  });
  for (BattleLandedThrow& landed : s.throws.landedThrows) {
    --landed.framesLeft;
  }
  std::erase_if(s.throws.landedThrows,
                [](const BattleLandedThrow& landed) { return landed.framesLeft <= 0; });
  // main.c: tickThrownItem: once the item reached the partner, removeTamerItem drops it
  // (TAMER_ITEM back to 0xFF).
  std::erase_if(s.throws.thrown, [&s](BattleThrownSprite& thrown) {
    if (!s.fight.battle || !s.fight.battle->thrownItemOf(thrown.thrower)) {
      if (s.fight.battle && thrown.target) {
        s.throws.landedThrows.push_back(
            {.thrown = coopThrowOf(thrown, game::coop::BattleThrowStage::Landed),
             .framesLeft = LandedThrowFrames});
      }
      return true;
    }
    const game::battle::FighterId target = s.fight.battle->thrownItemOf(thrown.thrower)->target;
    thrown.target = target;
    const std::optional<std::int32_t> frame = s.fight.battle->thrownItemFlightFrame(thrown.thrower);
    if (frame && thrown.flight) {
      thrown.flight = game::battle::stepItemFlight(
          *thrown.flight, s.fight.battle->state().fighters.at(target).position, *frame);
    } else {
      holdThrown(s, thrown);
    }
    return false;
  });
  showThrown(s);
}

void holdThrown(const BattleScreenState& s, BattleThrownSprite& thrown) {
  // addThrownItem, tickThrownItem: in the hand the item follows the node.
  const std::optional<glm::vec3> hand =
      thrown.hand ? s.desc.scene->parts().coop.coopViews.coopPlayerNodePoint(
                        *thrown.hand, BattleThrowHandNode, glm::vec3{0.0F})
                  : s.desc.scene->parts().actors.actorPoses.playerNodePoint(BattleThrowHandNode,
                                                                            glm::vec3{0.0F});
  if (!hand) {
    return;
  }
  thrown.flight = game::battle::ItemFlight{
      .point = battlePointOf(*hand), .height = static_cast<std::int32_t>(std::lround(hand->y))};
}

void showThrown(const BattleScreenState& s) {
  std::vector<FlyingItemSprite> flying;
  for (const BattleThrownSprite& thrown : s.throws.thrown) {
    if (thrown.flight) {
      flying.push_back({.position = {static_cast<float>(thrown.flight->point.x),
                                     static_cast<float>(thrown.flight->height),
                                     static_cast<float>(thrown.flight->point.z)},
                        .icon = thrown.icon,
                        .palette = thrown.palette,
                        .key = thrown.serial});
    }
  }
  s.desc.scene->parts().overlays.itemSprites.setFlyingItems(std::move(flying));
}

std::vector<game::coop::BattleThrow> coopThrows(const BattleScreenState& s) {
  std::vector<game::coop::BattleThrow> throws;
  for (const BattleLandedThrow& landed : s.throws.landedThrows) {
    if (throws.size() + 1 < game::coop::MaxBattleThrows) {
      throws.push_back(landed.thrown);
    }
  }
  for (const BattleThrownSprite& thrown : s.throws.thrown) {
    if (thrown.item.empty() || throws.size() >= game::coop::MaxBattleThrows) {
      continue;
    }
    game::coop::BattleThrow shown = coopThrowOf(thrown, game::coop::BattleThrowStage::Hand);
    if (thrown.flight && s.fight.battle && s.fight.battle->thrownItemFlightFrame(thrown.thrower)) {
      shown.stage = game::coop::BattleThrowStage::Flight;
      shown.x = thrown.flight->point.x;
      shown.z = thrown.flight->point.z;
      shown.height = thrown.flight->height;
    }
    throws.push_back(std::move(shown));
  }
  return throws;
}

// The battle's end drops a thrown item still on its way (item.c: removeTamerItem).
void endThrow(BattleScreenState& s) {
  s.throws.thrown.clear();
  s.throws.landedThrows.clear();
  s.throws.playerThrowing = false;
  if (s.desc.scene != nullptr) {
    s.desc.scene->parts().overlays.itemSprites.setFlyingItem(std::nullopt);
    for (const game::coop::PlayerId id : s.throws.coopThrowing) {
      static_cast<void>(s.desc.scene->parts().coop.coopBodies.playCoopPlayerClip(id, std::nullopt));
    }
  }
  s.throws.coopThrowing.clear();
}

} // namespace battle_steps
} // namespace dwe::app
