#pragma once

namespace dwe::app {

// anim.c: startAnimation switches clips at once, for the player, the partner and the NPCs alike;
// the partner ends a clip's pass before its walk changes (partner.c: partnerTickWalking, in
// game::field::PartnerFollow), which is what keeps it from popping.
inline constexpr float ClipFadeSeconds = 0.0F;

} // namespace dwe::app
