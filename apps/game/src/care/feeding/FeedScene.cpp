#include "care/feeding/FeedScene.hpp"

#include <CoreLog.hpp>
#include <FieldItemsAdapter.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <PartnerEvents.hpp>

#include <algorithm>
#include <string>
#include <string_view>

#include "feed_item.hpp"
#include "field/scene/FieldParts.hpp"

namespace dwe::app {

namespace {

using game::inventory::UseOutcome;

constexpr std::string_view NoFeedRules = "the ruleset has no field_items.feed";

const session::FeedRules* feedRulesOf(const session::FieldItemsAdapter& fieldItems) {
  const auto& rules = fieldItems.rules();
  if (rules.has_value() && rules->feed.has_value()) {
    return &*rules->feed;
  }
  return nullptr;
}

} // namespace

FeedScene::FeedScene(session::GameSession& session, session::InventoryAdapter& inventory,
                     const session::FieldItemsAdapter& fieldItems, FieldFeature& scene)
    : deps_{.session = &session,
            .inventory = &inventory,
            .fieldItems = &fieldItems,
            .scene = &scene} {}

bool FeedScene::canStart() const {
  return fieldIdle_ && !active() && feedRulesOf(*deps_.fieldItems) != nullptr &&
         deps_.session->playing() && deps_.session->partner().alive();
}

core::Result<UseOutcome> FeedScene::start(assets::ItemHandle item) {
  const session::FeedRules* feed = feedRulesOf(*deps_.fieldItems);
  if (feed == nullptr) {
    return core::fail(std::string{NoFeedRules});
  }
  auto offered = deps_.inventory->partnerUse().offer(*deps_.session, item);
  if (!offered) {
    return std::unexpected{offered.error()};
  }
  const UseOutcome outcome = offered->outcome;
  if (outcome != UseOutcome::Accepted && outcome != UseOutcome::Refused) {
    return outcome;
  }
  // game_menu.c: startFeedingItem: tamer state 6, partner state 5, the menu closes and the game
  // time runs. The engine asks the partner here, not as the player holds the item out (sub state
  // 4): the same roll, a moment earlier.
  meal_.item = item;
  meal_.feed = feed;
  meal_.accepted = outcome == UseOutcome::Accepted;
  meal_.relieves = meal_.accepted && offered->relievesToilet;
  game::field::Field& field = deps_.scene->field();
  field.stage().holds().holdForCare(true);
  field.actors().care().walkToRange(feed->rangeOf(deps_.session->care().partnerView().species));
  meal_.step = Step::Walk;
  core::logDebug("[port:feed] startFeedingItem (game_menu.c:2228): partner state 5, {}",
                 meal_.accepted ? "it takes it" : "it refuses it");
  return outcome;
}

// The original plays the eat clip (8) for every item, the Portable Potty too; dwe plays the
// toilet clip for it (apps/docs/architecture/game-variants.md, «Original bugs»).
std::uint32_t FeedScene::acceptClip() const {
  const auto& rules = deps_.fieldItems->rules();
  if (meal_.relieves && rules.has_value() && rules->toiletWalk.has_value()) {
    return rules->toiletWalk->partnerClip;
  }
  return meal_.feed->clips.partnerEat;
}

float FeedScene::frames(std::int32_t count) const {
  return static_cast<float>(count) * deps_.scene->field().rules().transition.frameSeconds;
}

void FeedScene::offer() {
  // partner.c: partnerTickFeedItem sub state 3: the player holds the item out.
  const session::FeedRules& feed = *meal_.feed;
  deps_.scene->parts().actors.playerSceneClip.setPlayerClip(feed.clips.playerOffer);
  deps_.scene->parts().actors.partnerSceneClip.playPartnerClip(feed.clips.partnerIdle);
  if (deps_.session->audio().sound() != nullptr) {
    deps_.session->audio().sound()->playSound(feed.sound.slot, feed.sound.sound);
  }
  core::logDebug("[port:feed] partnerTickFeedItem (partner.c:459): the player holds it out "
                 "(renderFeedingItem)");
  meal_.seconds = 0.0F;
  meal_.step = Step::Offer;
  showItem();
}

void FeedScene::showItem() {
  FeedItemPhase phase = FeedItemPhase::Walking;
  switch (meal_.step) {
  case Step::Offer:
    phase = FeedItemPhase::Offering;
    break;
  case Step::Eat:
    phase = meal_.relieves ? FeedItemPhase::Relieving : FeedItemPhase::Eating;
    break;
  case Step::Refuse:
    phase = FeedItemPhase::Refusing;
    break;
  case Step::Shrug:
    phase = FeedItemPhase::Shrugging;
    break;
  case Step::None:
  case Step::Walk:
    break;
  }
  const float frame = meal_.seconds / frames(1);
  std::optional<HeldItemSprite> held;
  if (meal_.item && feedItemHeld(phase, static_cast<std::int32_t>(frame))) {
    const assets::ItemEntry& entry = deps_.inventory->items().at(*meal_.item);
    if (const auto icon = entry.icon()) {
      held = HeldItemSprite{.node = FeedItemNode, .icon = icon->cell, .palette = icon->palette};
    }
  }
  deps_.scene->parts().overlays.itemSprites.setHeldItem(held);
}

// item.c: removeTamerItem: the item leaves the player's hand (TAMER_ITEM back to 0xFF) once the
// partner ate it or turned it down (partner.c, states 6 and 8).
void FeedScene::finish() {
  deps_.scene->parts().overlays.itemSprites.setHeldItem(std::nullopt);
  deps_.scene->parts().actors.playerSceneClip.setPlayerClip(std::nullopt);
  deps_.scene->parts().actors.partnerSceneClip.playPartnerClip(std::nullopt);
  deps_.scene->field().stage().holds().holdForCare(false);
  meal_.step = Step::None;
  meal_.item.reset();
  meal_.relieves = false;
}

bool FeedScene::tick(float seconds) {
  if (!active() || meal_.feed == nullptr) {
    return false;
  }
  deps_.scene->tick({}, seconds);
  deps_.session->tick(seconds);
  deps_.scene->finishTick();
  meal_.seconds += seconds;
  showItem();
  const session::FeedRules& feed = *meal_.feed;
  switch (meal_.step) {
  case Step::Walk:
    if (!deps_.scene->field().actors().care().walking()) {
      offer();
    }
    return false;
  case Step::Offer:
    // Sub state 4: past the offer clip's frame the partner eats it or refuses it.
    if (meal_.seconds > frames(feed.offerFrame)) {
      deps_.scene->parts().actors.partnerSceneClip.playPartnerClip(
          meal_.accepted ? acceptClip() : feed.clips.partnerRefuse);
      meal_.seconds = 0.0F;
      meal_.step = meal_.accepted ? Step::Eat : Step::Refuse;
    }
    return false;
  case Step::Eat:
    // Sub states 5 and 6: the player lowers the hand on the eat clip's frame; the item applies
    // once the clip ends.
    if (meal_.seconds >= frames(feed.handDownFrame)) {
      deps_.scene->parts().actors.playerSceneClip.setPlayerClip(std::nullopt);
    }
    if (deps_.scene->parts().actors.partnerSceneClip.partnerClipFinished() &&
        meal_.item.has_value()) {
      if (auto given = deps_.inventory->partnerUse().give(*deps_.session, *meal_.item); !given) {
        core::logWarning("[port:feed] partnerTickFeedItem: {}", given.error().message);
      }
      core::logDebug("[port:feed] partnerTickFeedItem (partner.c:491): the partner ate it");
      finish();
      return true;
    }
    return false;
  case Step::Refuse:
    // Sub state 7: after the refusal the player shrugs.
    if (deps_.scene->parts().actors.partnerSceneClip.partnerClipFinished()) {
      deps_.scene->parts().actors.partnerSceneClip.playPartnerClip(feed.clips.partnerIdle);
      deps_.scene->parts().actors.playerSceneClip.setPlayerClip(feed.clips.playerRefused);
      meal_.step = Step::Shrug;
    }
    return false;
  case Step::Shrug:
    // Sub state 8: the item stays in the bag.
    // A clip that repeats ends after its first pass, as anim.c's frame count does.
    if (deps_.scene->parts().actors.playerSceneClip.playerClipPlayedThrough()) {
      core::logDebug("[port:feed] partnerTickFeedItem (partner.c:515): refused, kept");
      finish();
      return true;
    }
    return false;
  case Step::None:
    break;
  }
  return false;
}

void FeedScene::cheer(std::span<const game::partner::PartnerEvent> events) {
  const session::FeedRules* feed = feedRulesOf(*deps_.fieldItems);
  const bool cheered = std::ranges::contains(events, game::partner::EventKind::Cheered,
                                             &game::partner::PartnerEvent::kind);
  if (feed == nullptr || !cheered) {
    return;
  }
  core::logDebug("[port:feed] partnerHandleFoodFeed (partner_impl.c:1641): glad, clip {}",
                 feed->clips.partnerCheer);
  deps_.scene->parts().actors.partnerSceneClip.playPartnerClipOnce(feed->clips.partnerCheer);
}

} // namespace dwe::app
