#pragma once

#include <dwe/assets/item_table.hpp>
#include <dwe/game/field/field.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "field_item_claim.hpp"

namespace dwe::session {
class FieldItemsAdapter;
class InventoryAdapter;
} // namespace dwe::session

namespace dwe::ui {
class Ui;
} // namespace dwe::ui

namespace dwe::game::story {
class SoundPort;
} // namespace dwe::game::story

namespace dwe::app {

// TAKE_ITEM_FRAME_COUNTER of the item notices (tamer.c: tamerTickPickupItem, tamerTickTakeChest):
// the original frames since the notice's box opened or since its last confirm, counted on each
// frame the notice waits for a confirm and kept at 10 at most. A confirm is taken once it is past 4
// for an item on the ground and past 5 for a chest.
struct ItemNoticeCounter {
  static constexpr std::int32_t Cap = 10;
  static constexpr std::int32_t GroundAfter = 4;
  static constexpr std::int32_t ChestAfter = 5;

  std::int32_t frames = 0;

  void reset() { frames = 0; }
  void tick() { frames = std::min(frames + 1, Cap); }
  [[nodiscard]] bool takes(bool chest) const { return frames > (chest ? ChestAfter : GroundAfter); }
};

// Opening: the chest's drawer slides out before its notice. Taken: the chest's item is in the
// bag and its notice waits for the confirm that closes it (tamerTickTakeChest state 4).
// Claiming: a co-op guest's take waits for the host. Gone: another player took it first.
enum class FieldItemStep : std::uint8_t {
  None,
  GroundItem,
  Opening,
  Chest,
  Taken,
  BagFull,
  Empty,
  Claiming,
  Gone
};

// The parts of FieldItemsScreen: what it reads and writes, its notice, the player and partner it
// holds, and a co-op guest's take.
struct FieldItemsParts {
  struct Deps {
    session::FieldItemsAdapter* items;
    const session::InventoryAdapter* inventory;
    ui::Ui* ui;
    game::story::SoundPort* sound;
  };
  struct Notice {
    FieldItemStep step = FieldItemStep::None;
    std::size_t slot = 0;
    // An item on the ground offered and its box not opened yet (tamerTickPickupItem state 1).
    bool boxDue = false;
    // The chest's drawer goes back in (the bag was full); the notice waits for it.
    bool closing = false;
    // The notice's box shrinks away; the document goes once it is gone.
    bool boxClosing = false;
    ItemNoticeCounter counter;
    // The time toward the notice's next original frame.
    double frameSeconds = 0.0;
    bool confirmHeld = false;
    // The answer setting last published (publishReady).
    std::string_view published;
  };
  struct Hold {
    // The notice holds the player and the field, and gives them back the tick after it closes.
    game::field::ItemHold field = game::field::ItemHold::None;
    // The player holds a clip of the notice, until the tick after it closes.
    bool playerClip = false;
    // The partner stands on its clip 0 for a chest, until the tick after its notice closes.
    bool partnerClip = false;
  };
  struct Coop {
    bool shared = false;
    bool claims = false;
    FieldItemClaim claim;
    // The item claimed, and the original frames its claim has waited.
    std::optional<assets::ItemHandle> claimed;
    std::int32_t claimFrames = 0;
  };

  Deps deps;
  Notice notice;
  Hold hold;
  Coop coop;
};

} // namespace dwe::app
