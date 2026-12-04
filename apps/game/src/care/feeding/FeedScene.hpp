#pragma once

#include <CommandId.hpp>
#include <RouteTable.hpp>
#include <dwe/assets/item_table.hpp>
#include <dwe/core/error.hpp>
#include <dwe/game/inventory/use.hpp>

#include <cstdint>
#include <optional>
#include <span>

#include "field/FieldFeature.hpp"

namespace dwe::game::partner {
struct PartnerEvent;
} // namespace dwe::game::partner

namespace dwe::session {
class FieldItemsAdapter;
class GameSession;
class InventoryAdapter;
struct FeedRules;
} // namespace dwe::session

namespace dwe::app {

// Giving the partner an item from the bag in the field (game_menu.c: startFeedingItem; partner.c:
// partnerTickFeedItem). The player stands while the game time runs; the partner walks to the
// distance it takes the item from, the player holds it out and the partner eats it, which then
// applies, or refuses it, and the item stays in the bag. Without the ruleset's feed rules the bag
// uses the item at once.
class FeedScene {
public:
  // Everything must outlive this object.
  FeedScene(session::GameSession& session, session::InventoryAdapter& inventory,
            const session::FieldItemsAdapter& fieldItems, FieldFeature& scene);

  [[nodiscard]] bool active() const { return meal_.step != Step::None; }

  // Keeps the pause menu shut while the scene plays.
  static constexpr std::string_view Name = "feed_scene";
  static constexpr auto routes() {
    return routing::commands(
        routing::hold<contract::CommandId::OpenMenu>(routing::when<&FeedScene::active>));
  }

  // Once per frame: whether the bag's Use could start the scene, which needs the field idle.
  void update(bool fieldIdle) { fieldIdle_ = fieldIdle; }
  [[nodiscard]] bool canStart() const;

  // The bag's Use (startFeedingItem): offers the item to the partner, which decides whether it
  // takes it. A refusal or a taken item starts the scene; any other outcome starts nothing and is
  // for the bag to show.
  core::Result<game::inventory::UseOutcome> start(assets::ItemHandle item);

  // One tick while active, the field's and the game time's; true on the tick it ends, when the
  // item applied or the partner refused it.
  bool tick(float seconds);

  // After a meal in the field (partnerTickFeedItem, then partnerHandleFoodFeed): a partner that
  // cheered (EventKind::Cheered) plays its glad clip once, back in its normal state.
  void cheer(std::span<const game::partner::PartnerEvent> events);

private:
  enum class Step : std::uint8_t { None, Walk, Offer, Eat, Refuse, Shrug };

  void offer();
  void finish();
  // Shows or hides the item in the player's hand for the step (renderFeedingItem).
  void showItem();
  [[nodiscard]] float frames(std::int32_t count) const;
  [[nodiscard]] std::uint32_t acceptClip() const;

  struct Deps {
    session::GameSession* session;
    session::InventoryAdapter* inventory;
    const session::FieldItemsAdapter* fieldItems;
    FieldFeature* scene;
  };
  // The meal on the way: its step, the item held out and what the partner made of it.
  struct Meal {
    Step step = Step::None;
    // The ruleset's feed rules while the scene plays.
    const session::FeedRules* feed = nullptr;
    // The item held out; the partner took it when the offer was Accepted.
    std::optional<assets::ItemHandle> item;
    bool accepted = false;
    bool relieves = false;
    // The time since the step's clip started.
    float seconds = 0.0F;
  };

  Deps deps_;
  Meal meal_;
  bool fieldIdle_ = false;
};

} // namespace dwe::app
