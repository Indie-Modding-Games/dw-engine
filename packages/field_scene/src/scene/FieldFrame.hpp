#pragma once

#include <cstdint>
#include <optional>

namespace dwe::app {

// Which of the field's characters a scene leaves drawn and whose camera draws them: another one is
// a cut.
struct SceneShot {
  bool sceneryHidden = false;
  bool partnerHidden = false;
  bool othersHidden = false;
  bool ownView = false;
  bool operator==(const SceneShot&) const = default;
};

struct FieldFrame {
  // Counts the updates; `cut` while the one under way shows another scene than the last.
  std::uint64_t number = 0;
  bool cut = false;
  SceneShot shot;
  // While update draws: how far past the last tick it draws (alpha times the tick), for the held
  // fighters' glides; nothing outside it, where the battle's logic reads their frame's places.
  std::optional<double> drawAhead;
  double tickSeconds = 0.0;
  // The same as a fraction of the tick (the loop's alpha).
  float drawAlpha = 0.0F;
  bool mapLayerHidden = false;
  // How far the models take the light of the ground they stand on, 0 to 1 (light/GroundTint.hpp).
  float groundLit = 0.0F;
  // How far they are lit for a battle, which keeps them brighter in the dark.
  float fightLit = 0.0F;
  // How strongly whoever must stay readable is drawn again over the mist (weather/MistCover.hpp).
  float shownOverMist = 0.0F;
  // The battle time given to the held fighters since the last update, and in this update.
  double fighterSecondsDue = 0.0;
  double fighterSeconds = 0.0;
};

} // namespace dwe::app
