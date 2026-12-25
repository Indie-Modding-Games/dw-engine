#pragma once

// The co-op shared world's interactions (#357): a host game and guest games, each with its own
// story and ground, talking through encoded messages as over the link.

#include <CoopProtocol.hpp>
#include <FieldItems.hpp>
#include <FieldNpcs.hpp>
#include <SceneWorld.hpp>
#include <StoryState.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

#include "CoopOutgoingSupport.hpp"
#include "coop/world/CoopWorld.hpp"
#include "coop/world/CoopWorldState.hpp"
#include "packages/game/field/tests/fixture.hpp"

namespace dwe::app::test::coop_world_state {

namespace coop = dwe::game::coop;
using dwe::app::test::messagesOf;
using dwe::game::field::Chest;
using dwe::game::field::ChestTrayOut;
using dwe::game::field::FieldItems;
using dwe::game::story::StoryState;
using dwe::net::Millis;

constexpr std::int32_t ChestTrigger = 670;
constexpr std::int32_t MedalTrigger = 0x16c;
constexpr std::int32_t TalkFacingTrigger = 44;
constexpr std::int32_t FrozenVariable = 0;

inline const dwe::assets::ItemTable& itemTable() {
  static const dwe::assets::ItemTable items = [] {
    dwe::assets::ItemEntry meat;
    meat.id = "meat";
    dwe::assets::ItemEntry disk;
    disk.id = "medicine";
    return dwe::assets::ItemTable{std::vector{meat, disk}};
  }();
  return items;
}

// The table's meat and medicine, as a field spawns them.
inline auto meatItem() {
  return itemTable().handleOf(itemTable().entries().front());
}
inline auto medicineItem() {
  return itemTable().handleOf(itemTable().entries().back());
}

// A script's move of the map's door 3.
inline coop::WorldEdit doorEdit() {
  return {.kind = coop::WorldEditKind::MapObject, .key = 3, .value = 1};
}

inline bool sharedRule(const coop::WorldEdit& edit) {
  if (edit.kind == coop::WorldEditKind::Trigger) {
    return edit.key != MedalTrigger && edit.key != TalkFacingTrigger;
  }
  return edit.kind != coop::WorldEditKind::Variable || edit.key != FrozenVariable;
}

// One game of the session: its story, its ground and chests, on its map.
struct WorldGame {
  StoryState story;
  FieldItems items{{.groundSlots = 11, .chestSlots = 2, .reachCells = 1}};
  std::string mapId = "room";
  std::uint32_t serial = 1;
  std::vector<coop::WorldEdit> mapEdits;
  // The item notice's take waiting for the host (a guest's game only sends it).
  FieldItemClaim claim;

  WorldGame() {
    items.enterMap(mapId);
    REQUIRE(items.chests().spawn({.item = itemTable().handleOf(itemTable().entries().front()),
                                  .position = {-1235.0F, 0.0F, -1587.0F},
                                  .rotation = 3072,
                                  .trigger = ChestTrigger,
                                  .taken = false,
                                  .tray = 0}));
  }

  CoopWorldView view() {
    return {.story = &story,
            .items = &items,
            .itemTable = &itemTable(),
            .mapId = mapId,
            .mapSerial = serial,
            .settled = true,
            .mapEdits = std::exchange(mapEdits, {}),
            .shared = sharedRule,
            .claim = &claim,
            .figuresMap = {}};
  }

  // The player takes the chest as FieldItemsAdapter::takeChest does: not once it shows taken.
  bool takeChest() {
    if (items.chests().slots()[0]->taken) {
      return false;
    }
    REQUIRE(story.setTrigger(ChestTrigger, true));
    items.chests().markTaken(0);
    return true;
  }
  // The item notice confirms a take of the chest or of a ground slot (FieldItemsScreen).
  void claimTake(bool chest, std::size_t index) {
    claim = {.state = FieldItemClaim::State::Asked, .chest = chest, .index = index, .number = 0};
  }
  [[nodiscard]] FieldItemClaim::State claimed() const { return claim.state; }
  // Whether an item lies in a ground slot.
  [[nodiscard]] bool lying(std::size_t slot) const {
    const auto ground = items.ground().slots();
    return slot < ground.size() && ground[slot].has_value();
  }
  [[nodiscard]] bool trigger(std::int32_t number) const {
    return story.trigger(number).value_or(false);
  }
};

// The wire: what a side sends arrives as the other side decodes it.
inline coop::Message wire(const coop::Message& message) {
  const auto decoded = coop::decode(coop::encode(message));
  REQUIRE(decoded);
  REQUIRE(decoded->has_value());
  return **decoded;
}

inline void deliver(const std::vector<CoopOutgoing>& out, coop::PlayerId to,
                    CoopGuestWorld& guest) {
  for (const CoopOutgoing& message : out) {
    if (message.to == to) {
      guest.receive(wire(message.message));
    }
  }
}

inline void deliver(const std::vector<CoopOutgoing>& out, coop::PlayerId from,
                    CoopHostWorld& host) {
  for (const CoopOutgoing& message : out) {
    host.receive(from, wire(message.message), Millis{0});
  }
}

inline void joinBoth(CoopHostWorld& host) {
  REQUIRE(host.join("One", "gabumon", Millis{0}) == coop::PlayerId{1});
  REQUIRE(host.join("Two", "patamon", Millis{0}) == coop::PlayerId{2});
}

// The host hears that a player stands on a map.
inline void hearStanding(CoopHostWorld& host, coop::PlayerId id, std::uint32_t sequence,
                         const std::string& map, Millis at = Millis{0}) {
  host.receive(id,
               coop::PlayerState{.player = id,
                                 .sequence = sequence,
                                 .epoch = 1,
                                 .mapId = map,
                                 .motion = coop::Motion::Idle},
               at);
}

// A host and two guests in session, each game agreed with the host (syncs taken).
struct WorldSession {
  WorldGame hostGame;
  WorldGame firstGame;
  WorldGame secondGame;
  CoopHostWorld host{"Host", "agumon"};
  CoopGuestWorld first{1};
  CoopGuestWorld second{2};

  WorldSession() {
    joinBoth(host);
    exchange();
  }

  // One tick of every game: the host's share goes out, the guests take it and answer.
  CoopWorldShare exchange() {
    auto hostView = hostGame.view();
    CoopWorldShare fromHost = host.share(hostView);
    deliver(fromHost.out, 1, first);
    deliver(fromHost.out, 2, second);
    auto firstView = firstGame.view();
    lastFirst = first.share(firstView);
    auto secondView = secondGame.view();
    lastSecond = second.share(secondView);
    deliver(lastFirst.out, 1, host);
    deliver(lastSecond.out, 2, host);
    return fromHost;
  }

  CoopWorldShare lastFirst;
  CoopWorldShare lastSecond;
};

} // namespace dwe::app::test::coop_world_state
