#include "inventory/field_items/FieldItemsScreen.hpp"

#include <AssetId.hpp>
#include <CoreLog.hpp>
#include <CoreMath.hpp>
#include <FieldFeature.hpp>
#include <FieldItems.hpp>
#include <FieldItemsAdapter.hpp>
#include <FieldParts.hpp>
#include <InventoryAdapter.hpp>
#include <MapDocument.hpp>
#include <NameKeys.hpp>
#include <StoryPorts.hpp>
#include <Ui.hpp>

#include <glm/gtc/matrix_transform.hpp>

#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "common.hpp"
#include "core/settings/StyleOptions.hpp"
#include "inventory/field_items/ItemDrawingsChoice.hpp"

namespace dwe::app {

namespace {

// "open" while the notice stands, "closing" once its box shrinks away.
constexpr std::string_view PhaseSetting = "field_item_notice.phase";
// How the document takes a confirm now: "sound", "quiet" (a chest's) or "" (not yet).
constexpr std::string_view AnswerSetting = "field_item_notice.answer";
constexpr std::string_view TextSetting = "field_item_notice.text";
constexpr std::string_view ItemSetting = "field_item_notice.item";
// tamer.c: tamerTickPickupItem and tamerTickTakeChest draw the item's name over the tamer's words
// (tamer_messages: "Woah!", "I can't hold anymore."); an empty chest shows only its own words.
constexpr std::string_view FoundText = "main.tamer_messages.0000";
constexpr std::string_view BagFullText = "main.tamer_messages.0001";
constexpr std::string_view EmptyText = "main.tamer_messages.0002";
// Co-op: another player took the item first (#357).
constexpr std::string_view GoneText = "online.coop.item_gone";
// A co-op guest's take waits this many original frames (ten seconds) for the host's word, then
// counts as refused.
constexpr std::int32_t ClaimWaitFrames = 200;
// map_object.c: CHEST_TMD and CHEST_SCALE (1).
constexpr std::string_view ChestModel = "model/etcna/taka";
// tamerTickTakeChest state 0: startAnimation(player, 0), and partnerTickIdle's clip 0.
constexpr std::uint32_t StandClip = 0;

bool chestStep(const FieldItemsParts& parts) {
  return parts.hold.field == game::field::ItemHold::Chest;
}

// Whether the step takes a confirm on this frame of the counter.
bool ready(const FieldItemsParts& parts) {
  const FieldItemsParts::Notice& notice = parts.notice;
  return notice.step != FieldItemStep::None && !notice.boxDue &&
         notice.step != FieldItemStep::Opening && notice.step != FieldItemStep::Claiming &&
         !notice.closing && notice.counter.takes(chestStep(parts));
}

void playPickupSound(const FieldItemsParts::Deps& deps) {
  if (const auto& rules = deps.items->rules(); rules && deps.sound != nullptr) {
    deps.sound->playSound(rules->pickupSound.slot, rules->pickupSound.sound);
  }
}

// tamerTickPickupItem and tamerTickTakeChest state 4: tamerSetState(0), and for a chest
// partnerSetState(1) and setCameraFollowPlayer; the clips of the walk and the follow start on
// the next frame.
void releaseHold(FieldItemsParts::Hold& hold, FieldFeature& scene) {
  if (std::exchange(hold.field, game::field::ItemHold::None) != game::field::ItemHold::None) {
    scene.field().stage().holds().holdForItem(game::field::ItemHold::None);
  }
  if (std::exchange(hold.playerClip, false)) {
    scene.parts().actors.playerSceneClip.playPlayerSceneClip(std::nullopt);
  }
  if (std::exchange(hold.partnerClip, false)) {
    scene.parts().actors.partnerSceneClip.playPartnerClip(std::nullopt);
  }
}

// tamerTickPickupItem state 0: the player crouches for the item, the words are written, and the
// box opens on the next frame (state 1).
void offerGround(FieldItemsParts& parts, FieldFeature& scene, std::size_t slot) {
  parts.notice.slot = slot;
  parts.notice.step = FieldItemStep::GroundItem;
  parts.notice.boxDue = true;
  parts.notice.frameSeconds = 0.0;
  parts.hold.field = game::field::ItemHold::Ground;
  scene.field().stage().holds().holdForItem(parts.hold.field);
  if (const auto& rules = parts.deps.items->rules(); rules && rules->pickupPlayerClip) {
    core::logDebug("[port:field_items] tamerTickPickupItem (tamer.c:1417): startAnimation({})",
                   *rules->pickupPlayerClip);
    scene.parts().actors.playerSceneClip.playPlayerSceneClip(rules->pickupPlayerClip);
    parts.hold.playerClip = true;
  }
}

// tamerTickTakeChest state 0: the player stands on clip 0 turned to the chest, the partner stands
// on its clip 0 (partnerSetState(0xb): partnerTickIdle), and from the next frame the drawer
// slides out (state 1); the notice comes once it is out, at once for a taken chest's.
void offerChest(FieldItemsParts& parts, FieldFeature& scene, std::size_t slot,
                const game::field::Chest& chest) {
  parts.notice.slot = slot;
  core::logDebug("[port:field_items] checkChestCollision (tamer.c:1287): chest {} taken {}", slot,
                 chest.taken);
  game::field::Field& field = scene.field();
  parts.hold.field = game::field::ItemHold::Chest;
  field.stage().holds().holdForItem(parts.hold.field);
  field.actors().host().turnTo(game::field::chestPlace(chest));
  scene.parts().actors.playerSceneClip.playPlayerSceneClip(StandClip);
  parts.hold.playerClip = true;
  scene.parts().actors.partnerSceneClip.playPartnerClip(StandClip);
  parts.hold.partnerClip = true;
  core::logDebug("[port:field_items] tamerTickTakeChest (tamer.c:1510): startAnimation(0), "
                 "partnerSetState(0xb), entityLookAtLocation");
  parts.notice.step = FieldItemStep::Opening;
  parts.notice.closing = false;
  parts.notice.frameSeconds = 0.0;
}

} // namespace

FieldItemsScreen::FieldItemsScreen(session::FieldItemsAdapter& items,
                                   const session::InventoryAdapter& inventory, ui::Ui& ui,
                                   game::story::SoundPort* sound)
    : parts_{.deps = {.items = &items, .inventory = &inventory, .ui = &ui, .sound = sound},
             .notice = {},
             .hold = {},
             .coop = {}} {}

bool FieldItemsScreen::tick(FieldFeature& scene, bool confirm, double seconds, bool walking) {
  FieldItemsParts::Notice& notice = parts_.notice;
  if (active()) {
    notice.frameSeconds += seconds;
    while (active() && notice.frameSeconds >= OriginalFrameSeconds) {
      notice.frameSeconds -= OriginalFrameSeconds;
      originalFrame();
    }
    return confirm;
  }
  releaseHold(parts_.hold, scene);
  if (notice.boxClosing && parts_.deps.ui->isVisible(FieldItemNoticeDocument)) {
    return confirm;
  }
  notice.boxClosing = false;
  if (!walking) {
    return false;
  }
  game::field::FieldItems& items = parts_.deps.items->items();
  items.enterMap(scene.field().terrain().mapId());
  const assets::CollisionCell cell =
      assets::collisionCellAt(scene.field().actors().host().state().position);
  if (const std::optional<std::size_t> slot = items.ground().offerPickup(cell)) {
    if (items.ground().at(*slot)) {
      offerGround(parts_, scene, *slot);
    }
    return confirm;
  }
  if (!confirm) {
    return false;
  }
  const std::optional<std::size_t> chest = items.chests().inReach(cell);
  if (!chest) {
    return false;
  }
  const auto inReach = items.chests().at(*chest);
  if (!inReach) {
    return false;
  }
  offerChest(parts_, scene, *chest, *inReach);
  return true;
}

void FieldItemsScreen::press(const input::InputState& input) {
  parts_.notice.confirmHeld = input.isDown("confirm");
}

void FieldItemsScreen::originalFrame() {
  game::field::FieldItems& items = parts_.deps.items->items();
  if (parts_.notice.boxDue) {
    // tamerTickPickupItem state 1: createAnimatedUIBox, and the counter waits from 0.
    const auto ground = items.ground().at(parts_.notice.slot);
    if (!ground) {
      close();
      return;
    }
    parts_.notice.boxDue = false;
    parts_.notice.counter.reset();
    show(FieldItemStep::GroundItem, FoundText, ground->item);
    return;
  }
  if (parts_.notice.step == FieldItemStep::Opening) {
    if (!items.chests().slideTrayOut(parts_.notice.slot)) {
      return;
    }
    parts_.notice.counter.reset();
    const auto chest = items.chests().at(parts_.notice.slot);
    if (!chest) {
      close();
    } else if (chest->taken) {
      show(FieldItemStep::Empty, EmptyText, chest->item);
    } else {
      show(FieldItemStep::Chest, FoundText, chest->item);
    }
    return;
  }
  if (parts_.notice.step == FieldItemStep::Claiming) {
    settleClaim();
    return;
  }
  if (parts_.notice.closing) {
    // tamerTickTakeChest state 3: the bag was full, the drawer goes back in; the counter waits.
    if (items.chests().slideTrayIn(parts_.notice.slot)) {
      parts_.notice.closing = false;
    }
    return;
  }
  parts_.notice.counter.tick();
  publishReady();
  // tamerTickTakeChest states 2 and 4 read the button held (POLLED_INPUT): one held from before
  // the box opened answers it as soon as the counter lets it.
  if (chestStep(parts_) && parts_.notice.confirmHeld && ready(parts_)) {
    answer();
  }
}

void FieldItemsScreen::publishReady() {
  // The document sounds a confirm the notice takes (tamerTickPickupItem: playSound(0, 3)); a
  // chest's takes it silently and a press before the counter lets it is lost.
  std::string_view answer;
  if (ready(parts_)) {
    answer = chestStep(parts_) ? "quiet" : "sound";
  }
  if (answer != parts_.notice.published) {
    parts_.notice.published = answer;
    parts_.deps.ui->setSetting(AnswerSetting, std::string{answer});
  }
}

void FieldItemsScreen::show(FieldFeature& scene) const {
  std::vector<GroundItemSprite> sprites;
  const assets::ItemTable& table = parts_.deps.inventory->items();
  for (const std::optional<game::field::GroundItem>& ground :
       parts_.deps.items->items().ground().slots()) {
    if (!ground) {
      continue;
    }
    const assets::ItemEntry& entry = table.at(ground->item);
    if (const auto icon = entry.icon()) {
      sprites.push_back(
          {.position = ground->position, .icon = icon->cell, .palette = icon->palette});
    }
  }
  const ui::Ui& ui = *parts_.deps.ui;
  const ui::UiValue style = ui.setting(ItemArtSetting);
  const std::string* itemArt = std::get_if<std::string>(&style);
  scene.parts().overlays.itemSprites.setDrawings(
      itemDrawingsOf(ui.skin(), itemArt != nullptr ? *itemArt : std::string_view{}));
  scene.parts().overlays.itemSprites.setGroundItems(std::move(sprites));
  // map_object.c: renderChest draws each chest at its place turned by its rotation, and its drawer
  // (the second object, linked to the chest) moved along the chest's own z (the original's -z is
  // the world's +z: core::fromOriginalAxes).
  std::vector<PropPlace> chests;
  for (const std::optional<game::field::Chest>& chest :
       parts_.deps.items->items().chests().slots()) {
    if (!chest) {
      continue;
    }
    const float yaw = -static_cast<float>(chest->rotation) * 2.0F * std::numbers::pi_v<float> /
                      static_cast<float>(core::OriginalAnglePerTurn);
    const glm::mat4 world =
        glm::rotate(glm::translate(glm::mat4{1.0F}, game::field::chestPlace(*chest)), yaw,
                    glm::vec3{0.0F, 1.0F, 0.0F});
    const glm::vec3 drawer =
        core::fromOriginalAxes(glm::vec3{0.0F, 0.0F, static_cast<float>(chest->tray)});
    chests.push_back({.world = world,
                      .joints = {glm::mat4{1.0F}, glm::translate(glm::mat4{1.0F}, drawer)},
                      .tint = glm::vec4{1.0F}});
  }
  if (auto model = assets::AssetId::parse(ChestModel)) {
    scene.parts().maps.props.setPosedProps(*model, std::move(chests));
  }
}

void FieldItemsScreen::noticeClosed() {
  if (parts_.notice.boxClosing) {
    parts_.notice.boxClosing = false;
    parts_.deps.ui->hide(FieldItemNoticeDocument);
  }
}

void FieldItemsScreen::confirmNotice() {
  if (!ready(parts_)) {
    // tamer.c: the confirm counts only past the counter's wait, with the box in place and no
    // drawer moving (tamerTickTakeChest states 1 and 3).
    core::logDebug("[port:field_items] a confirm on the notice's frame {} is not taken",
                   parts_.notice.counter.frames);
    return;
  }
  answer();
}

void FieldItemsScreen::answer() {
  parts_.notice.counter.reset();
  switch (parts_.notice.step) {
  case FieldItemStep::GroundItem: {
    if (const auto lying = parts_.deps.items->items().ground().at(parts_.notice.slot);
        lying && claimTake(lying->item)) {
      return;
    }
    const session::TakeOutcome outcome = parts_.deps.items->pickups().pickUp(parts_.notice.slot);
    if (outcome == session::TakeOutcome::BagFull) {
      // tamerTickPickupItem state 3: the second words, and the counter waits again.
      if (const auto ground = parts_.deps.items->items().ground().at(parts_.notice.slot)) {
        show(FieldItemStep::BagFull, BagFullText, ground->item);
        publishReady();
        return;
      }
    } else if (outcome == session::TakeOutcome::Taken) {
      playPickupSound(parts_.deps);
    } else if (parts_.coop.shared) {
      // Co-op: another player picked it up while the notice was open.
      show(FieldItemStep::Gone, GoneText, std::nullopt);
      publishReady();
      return;
    }
    close();
    return;
  }
  case FieldItemStep::Chest: {
    if (const auto chest = parts_.deps.items->items().chests().at(parts_.notice.slot);
        chest && !chest->taken && claimTake(chest->item)) {
      return;
    }
    // tamerTickTakeChest state 2: the item is the player's (setTrigger) and the notice waits for
    // the confirm that closes it (state 4); with the bag full the drawer goes back in (state 3)
    // under the second words.
    const session::TakeOutcome outcome = parts_.deps.items->pickups().takeChest(parts_.notice.slot);
    if (outcome == session::TakeOutcome::Taken) {
      parts_.notice.step = FieldItemStep::Taken;
    } else if (const auto chest = parts_.deps.items->items().chests().at(parts_.notice.slot);
               outcome == session::TakeOutcome::BagFull && chest) {
      parts_.notice.closing = true;
      show(FieldItemStep::BagFull, BagFullText, chest->item);
    } else if (parts_.coop.shared) {
      // Co-op: another player emptied it while the notice was open.
      show(FieldItemStep::Gone, GoneText, std::nullopt);
    } else {
      close();
      return;
    }
    publishReady();
    return;
  }
  case FieldItemStep::Taken:
  case FieldItemStep::BagFull:
  case FieldItemStep::Empty:
  case FieldItemStep::Gone:
    close();
    return;
  case FieldItemStep::None:
  case FieldItemStep::Opening:
  case FieldItemStep::Claiming:
    return;
  }
}

bool FieldItemsScreen::claimTake(assets::ItemHandle item) {
  if (!parts_.coop.claims || !parts_.deps.inventory->inventory().hasRoomFor(item)) {
    return false;
  }
  parts_.coop.claim = {.state = FieldItemClaim::State::Asked,
                       .chest = chestStep(parts_),
                       .index = parts_.notice.slot,
                       .number = 0};
  parts_.coop.claimed = item;
  parts_.coop.claimFrames = 0;
  parts_.notice.step = FieldItemStep::Claiming;
  publishReady();
  return true;
}

void FieldItemsScreen::settleClaim() {
  game::field::FieldItems& items = parts_.deps.items->items();
  const bool chest = parts_.coop.claim.chest;
  switch (parts_.coop.claim.state) {
  case FieldItemClaim::State::Granted: {
    parts_.coop.claim = {};
    if (chest) {
      // The host set the chest's trigger; the drawer stays out and the notice waits for the
      // confirm that closes it, as for a chest taken in single player.
      (void)parts_.deps.items->pickups().receive(*parts_.coop.claimed);
      if (const auto placed = items.chests().at(parts_.notice.slot); placed && !placed->taken) {
        items.chests().markTaken(parts_.notice.slot);
      }
      parts_.notice.step = FieldItemStep::Taken;
      parts_.notice.counter.reset();
      publishReady();
      return;
    }
    const auto lying = items.ground().at(parts_.notice.slot);
    const session::TakeOutcome outcome =
        lying && lying->item == *parts_.coop.claimed
            ? parts_.deps.items->pickups().pickUp(parts_.notice.slot)
            : parts_.deps.items->pickups().receive(*parts_.coop.claimed);
    if (outcome == session::TakeOutcome::Taken) {
      playPickupSound(parts_.deps);
    }
    close();
    return;
  }
  case FieldItemClaim::State::Refused:
    break;
  case FieldItemClaim::State::None:
  case FieldItemClaim::State::Asked:
  case FieldItemClaim::State::Sent:
    if (++parts_.coop.claimFrames <= ClaimWaitFrames) {
      return;
    }
    core::logWarning("coop: no answer from the host on taking '{}'; the take is dropped",
                     parts_.deps.inventory->items().at(*parts_.coop.claimed).id);
    break;
  }
  parts_.coop.claim = {};
  parts_.notice.counter.reset();
  show(FieldItemStep::Gone, GoneText, std::nullopt);
  publishReady();
}

void FieldItemsScreen::show(FieldItemStep step, std::string_view text,
                            std::optional<assets::ItemHandle> item) {
  parts_.notice.step = step;
  const screens::NameKeys names{nullptr, &parts_.deps.inventory->items(), nullptr};
  parts_.deps.ui->setSetting(
      ItemSetting, step == FieldItemStep::Empty || !item ? std::string{} : names.item(*item));
  parts_.deps.ui->setSetting(TextSetting, std::string{text});
  parts_.deps.ui->setSetting(PhaseSetting, std::string{"open"});
  parts_.deps.ui->show(FieldItemNoticeDocument, true);
}

void FieldItemsScreen::close() {
  const bool shown = parts_.notice.step != FieldItemStep::Opening && !parts_.notice.boxDue;
  parts_.notice.step = FieldItemStep::None;
  parts_.coop.claim = {};
  parts_.notice.boxDue = false;
  parts_.notice.closing = false;
  publishReady();
  if (!shown) {
    parts_.deps.ui->hide(FieldItemNoticeDocument);
    return;
  }
  // removeAnimatedUIBox: the box shrinks back into the player while the player walks again; the
  // document sends field_item_notice_closed once it is gone.
  parts_.notice.boxClosing = true;
  parts_.deps.ui->setSetting(PhaseSetting, std::string{"closing"});
}

} // namespace dwe::app
