#pragma once

#include <FieldBodies.hpp>

#include <cstdint>
#include <optional>

namespace dwe::game::field {

// The screen coming back after a map change or a held shade (fade.c: fadeFromBlack, renderFadeIn),
// and the shade it leaves (FADE_PROGRESS).
class FadeIn {
public:
  explicit FadeIn(const FieldBodies& bodies) : bodies_(&bodies) {}

  // A fade in over `frames`; `holds`: the player waits for it to end.
  void start(std::int32_t frames, bool holds);
  void stop() { seconds_.reset(); }
  [[nodiscard]] bool running() const { return seconds_.has_value(); }
  // The shade the screen holds now (fade.c: FADE_PROGRESS), nothing when no fade has run.
  [[nodiscard]] std::optional<std::int32_t> shadeNow() const;
  // A fade the field does not run (the story's fade to white, WhiteFade) drew `shade`:
  // FADE_PROGRESS is shared, so the next map change fades out from it.
  void setShade(std::int32_t shade) { progress_ = shade; }
  // A fade out another screen runs (a fled battle's fadeToBlack, battle_tick.c: handleCommands)
  // drew `shade`: the screen keeps it after that screen ends, until a map change fades on from it
  // or MapTransition::releaseShade fades it back in. A fade in under way stops.
  void hold(std::int32_t shade);
  [[nodiscard]] bool held() const { return held_; }
  bool takeHeld();
  // Runs only the map change's fade in, for the ticks something else holds the field (a battle).
  // fade.c: renderFadeIn is a drawn object (addObject 4005) that steps on every frame the game
  // draws, whatever runs the logic, so a battle a script starts before the fade in ends (a story
  // battle right after a map change) still sees the screen come back.
  void tick(float seconds);
  // Whether the fade in still has frames to go before the one that gives a held player back
  // control.
  [[nodiscard]] bool coming() const;
  // Steps the fade in of a free tick; true while it still holds the player.
  bool holdsPlayer(float seconds);
  // How much the fade in or the held shade takes away from the screen, 0 to 1.
  [[nodiscard]] float darkness() const;

private:
  void end();

  const FieldBodies* bodies_;
  // How long the fade in after entering a map has run; nothing once it ends.
  std::optional<float> seconds_;
  // How many frames that fade in lasts (fadeFromBlack's length).
  std::int32_t frames_ = 20;
  // Whether the fade in holds the player: after a warp it does (tamer.c: tamerTickChangeMap); after
  // a script's map change only the script's hold does (map.c: scriptTickChangeMap).
  bool holds_ = true;
  // The shade the last fade in ended on (fade.c: FADE_PROGRESS), where a fade out starts when none
  // runs; nothing before any, for what a whole warp's fade in leaves.
  std::optional<std::int32_t> progress_;
  // Whether the screen keeps progress_ while no fade of the field runs (hold).
  bool held_ = false;
};

} // namespace dwe::game::field
