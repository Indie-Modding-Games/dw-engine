#pragma once

#include <GameCalendar.hpp>
#include <TamerPerks.hpp>

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <string>

// Player level perks (apps/docs/architecture/rulesets.md, «Player level perks») as the session
// applies them: the partner's regen while the player walks and the new egg's lifetime here; the
// battle adapter puts the learning roll and the bits on the partner's fighter and the fishing
// adapter adds the line's strength.
namespace dwe::session {

class GameSession;
struct SessionParts;

// The knobs in force for the session's player level; none without the tamer_perks section.
[[nodiscard]] ruleset::PerkKnobs perksInForce(const GameSession& session);

// Counts the game minutes the player walks: a minute counts when the player moved during it.
class WalkClock {
public:
  // One tick: whether the player moved, and the minute boundaries it crossed. Gives the walked
  // hours it completed.
  std::int32_t step(bool moved, std::int64_t minutesCrossed);

private:
  bool moved_ = false;
  std::int64_t minutes_ = 0;
};

// `percent` of `max`, rounded down but at least 1 while both are above 0.
[[nodiscard]] std::int32_t regainOf(std::int32_t max, std::int32_t percent);

class SessionPerks {
public:
  explicit SessionPerks(SessionParts& parts);

  // Each live tick: the partner regains HP and MP for each game hour the player walked.
  void tick(const ruleset::ClockAdvance& advance);
  // A new egg gets the lifetime the perks add.
  void afterRebirth();

private:
  [[nodiscard]] bool playerMoved();

  SessionParts* parts_;
  WalkClock walk_;
  std::string lastMap_;
  std::optional<glm::vec3> lastPosition_;
};

} // namespace dwe::session
