#pragma once

#include <FieldBodies.hpp>
#include <SceneComponents.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <optional>

namespace dwe::game::field {

class Field;

// The partner's walks while a care scene holds the player.
class CareWalks {
public:
  CareWalks(Field& field, const FieldBodies& bodies) : field_(&field), bodies_(&bodies) {}

  // The partner walks until its ground distance to the player crosses `range`, toward the player
  // from farther and away from it from closer, while the player looks at it (partner.c:
  // partnerTickFeedItem sub states 0 to 2, checkEatDistance).
  void walkToRange(float range);
  // The partner goes to `point` with `motion` (Walk or Run), the player looking at it (partner.c:
  // tickPartnerToilet, tickEntityWalkTo).
  void walkTo(glm::vec3 point, scene::Motion motion);
  // The partner runs up to the player until it is within its running distance (partner.c:
  // tickWildPoop sub state 1, getPartnerTamerCloseness > 0); it stays where it is if it already is.
  void runUp();
  // The same with the walk clip and through walls, as it comes to the player before it evolves
  // (partner.c: partnerTickEvolving sub state 1, getPartnerTamerCloseness > 0: only the clip's
  // momentum moves it, anim.c: tickAnimation, with no collision test).
  void walkUp();
  // Whether either walk goes on; once a walk to a range is over, the two face each other.
  [[nodiscard]] bool walking() const { return walk_.has_value(); }
  void stop() { walk_.reset(); }
  void tick(float seconds);
  // Seconds the partner's clip of its care walks has played, kept across walks on with it.
  [[nodiscard]] float clipSeconds() const { return clipSeconds_; }

private:
  struct Walk {
    float range = 0.0F;
    bool away = false;
    std::optional<glm::vec3> point;
    scene::Motion motion = scene::Motion::Walk;
    // Whether a walk to a range stops at walls.
    bool collides = true;
  };

  // runUp and walkUp: up to the player's running distance with `motion`.
  void comeUp(scene::Motion motion, bool collides);
  // One step of the partner's care walk along `heading`. A walk to a point does not collide: in
  // partner state 6 and 9 (tickPartnerToilet, partnerTickEatShit) the clip's root motion carries
  // the partner, with no partnerTickCollision, so it runs into the toilet's hut.
  void step(glm::vec2 heading, float distance, scene::Motion motion, float seconds, bool collides);

  Field* field_;
  const FieldBodies* bodies_;
  std::optional<Walk> walk_;
  float clipSeconds_ = 0.0F;
};

} // namespace dwe::game::field
