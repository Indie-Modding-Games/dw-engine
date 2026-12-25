#pragma once

namespace dwe::app {

// What has the field on this frame.
struct FieldClaims {
  // A battle, a gym course, the fishing, one of the partner's scenes, a fade or a map change.
  bool scene = false;
  // A script that runs or is about to start, or a hold it left on.
  bool script = false;

  // Whether one of the partner's scenes (a pile, the toilet, eating, praise, sleep) may start.
  // script_interp.c: scriptPauseGame takes the partner out of its normal state, the only one these
  // scenes start from (partner.c: partnerTickNormal). One started under a script waited for a run
  // the script's hold did not move, and the script for a gym course that the scene kept waiting:
  // nobody let the player go.
  [[nodiscard]] constexpr bool partnerSceneMayStart() const { return !scene && !script; }
};

} // namespace dwe::app
