#pragma once

#include <PartnerEffects.hpp>
#include <PartnerEvents.hpp>
#include <PartnerView.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::session {

struct SessionParts;

// The player's care commands to the partner and the partner's events: each command routes the
// events it causes (autosaves, the tamer's level, a death's rebirth) and writes a requested
// autosave.
class SessionCare {
public:
  explicit SessionCare(SessionParts& parts);

  [[nodiscard]] bool refuses(const game::partner::ItemOffer& offer);
  void feed(const game::partner::FoodEffect& food);
  bool cure(const game::partner::CureEffect& cure);
  // Nothing for a care-free partner (PartnerMood::takesPraise).
  void scold();
  void praise();
  void useToilet();
  // The partner eats a pile of this size from the ground (partner_impl.c: handleEatingPoop).
  void eatPoop(std::int32_t pileSize);
  // The field's pile scene (partner.c: tickWildPoop): the pile with its care effects at the
  // squat, the tamer level at the end.
  void leaveWildPile();
  void finishWildPoop();
  // After a command changed the partner (an item, an evolution, the sleep): routes the partner's
  // events and writes a requested autosave, as the care commands do.
  void afterCommand();

  // What the UI shows of the partner; only while playing().
  [[nodiscard]] PartnerView partnerView() const;

  // The partner's events since the last call, of every tick and command, for the UI: a frame that
  // runs several ticks takes them all.
  [[nodiscard]] std::vector<game::partner::PartnerEvent> takePartnerEvents();
  // Routes the partner's new events to the session and the systems, each tick and command.
  void routeEvents();
  // A new or loaded playthrough has no events waiting.
  void forgetEvents() { events_.clear(); }

  // Whether the story plays the death and asks for the rebirth itself (StoryScenes); otherwise a
  // dead partner is reborn at once.
  void setRebirthByStory(bool byStory) { rebirthByStory_ = byStory; }
  // Gives the dead partner its new form; `egg` is the egg box's (Partner::rebirth). The events are
  // routed with the session's next ones.
  void rebirthPartner(std::optional<std::size_t> egg = std::nullopt);

private:
  SessionParts* parts_;
  std::vector<game::partner::PartnerEvent> events_;
  bool rebirthByStory_ = false;
};

} // namespace dwe::session
