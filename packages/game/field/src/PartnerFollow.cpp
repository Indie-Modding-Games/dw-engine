#include <CoreOriginalMath.hpp>
#include <PartnerFollow.hpp>

#include <utility>

namespace dwe::game::field {

PartnerFollow::PartnerFollow(std::int32_t radius, assets::ClipMotions clips)
    : steps_(radius), body_(std::move(clips)) {}

void PartnerFollow::place(OriginalPoint at, std::int32_t rotation) {
  gait_.reset();
  body_.place(at, rotation);
}

void PartnerFollow::playFrom(std::int32_t clip, std::size_t frame, OriginalPoint fraction) {
  gait_.want(clip);
  body_.playFrom(clip, frame, fraction);
}

void PartnerFollow::face(const Frame& frame) {
  // It looks at the oldest cell of its trail, or at the player.
  const OriginalPoint at = body_.position();
  if (const auto target = trail_.head()) {
    const OriginalPoint centre = PartnerTrail::centreOf(*target);
    body_.rotation() = core::original::atan4096(centre.z - at.z, centre.x - at.x);
    if (PartnerTrail::cellOf(at) == *target) {
      trail_.pop();
    }
  } else {
    body_.rotation() = core::original::atan4096(frame.player.z - at.z, frame.player.x - at.x);
  }
}

void PartnerFollow::tick(const Frame& frame) {
  // map.c: partnerTickCollision.
  trail_.tick(frame.map, frame.player, body_.position());
  const std::int32_t before = body_.rotation();
  face(frame);
  body_.playing().held = 0;
  const PartnerBlocker blocker = steps_.check(frame, body_, false);
  if (blocker == PartnerBlocker::Player || blocker == PartnerBlocker::Npc) {
    // Against the player or an NPC (not a wall): the facing it had, and the grace past the
    // player.
    body_.rotation() = before;
    steps_.grace(frame, body_);
  }
  gait_.tick(frame, steps_.closeness(body_.position(), frame.player), body_,
             [&] { return steps_.check(frame, body_, false) == PartnerBlocker::Player; });
  // partnerTickOverworld: the clip after the partner's state.
  body_.tick();
}

} // namespace dwe::game::field
