#pragma once

#include <DigimonTable.hpp>
#include <EvolutionAdapter.hpp>
#include <FishingAdapter.hpp>
#include <GameSession.hpp>
#include <PartnerEvents.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "evolution/scene/EvolutionSteps.hpp"
#include "evolving_bubble.hpp"

namespace dwe::app {

// Whether the evolution scene runs (true or false), for the test routes: an evolution's values are
// set once its scene has ended.
inline constexpr std::string_view EvolutionActiveSetting = "evolution.active";

// The evolution scene on the field (partner.c: partnerTickEvolving; main/evl.c:
// tickEvoSequenceLoading; evl.c: EVL_tickEvoSequence): the field holds the player and the game time
// stops while the partner walks up to the player, then the field waits while the scenery goes, the
// camera closes in on the partner and circles it, the partner bursts, grows to its new form's size
// and is drawn as that form on the original's frame. The session evolved the partner already; the
// scene only shows it.
class EvolutionScene {
public:
  // The desc's pointees must outlive the scene.
  explicit EvolutionScene(const EvolutionSceneDesc& desc);

  // Whether the field and the game time wait for the scene.
  [[nodiscard]] bool active() const { return parts_.run.phase != EvolutionPhase::Idle; }

  // The frame of the evolving bubble over the partner (evolving_bubble.hpp), 1 to 51, or 0 while
  // it is not drawn. It hangs over the form the field draws (drawnSpecies), as the original's over
  // the entity that has not changed yet.
  [[nodiscard]] std::int32_t bubbleFrame() const {
    return parts_.run.phase == EvolutionPhase::Gathering ? evolvingBubbleFrame(parts_.run.frame)
                                                         : 0;
  }
  // The form the field draws now: the old one until the scene shows the new one.
  [[nodiscard]] const std::string& drawnSpecies() const { return parts_.run.drawn; }
  // The new form once the scene draws it, until the scene ends; nothing before it or while the
  // scene is being cancelled.
  [[nodiscard]] std::optional<std::string_view> shownNewForm() const {
    const EvolutionRun& run = parts_.run;
    if (!active() || run.phase == EvolutionPhase::Cancelling || run.target.empty() ||
        run.drawn != run.target) {
      return std::nullopt;
    }
    return run.target;
  }

  // Takes the partner's evolutions (Evolved) for the scene and returns the events left for
  // showPartnerEvents; a rebirth (Reborn) tells the scene the form the field now draws.
  [[nodiscard]] std::vector<game::partner::PartnerEvent>
  take(std::span<const game::partner::PartnerEvent> events);

  void tick(double seconds);

  // Hold to cancel (an engine improvement, the hold_to_cancel_evolution option): whether the cancel
  // control is down this tick. The scene of an evolution the session holds
  // (EvolutionAdapter::heldTarget) stops when it is held for CancelHold::Frames while the old form
  // is still all there is to see, from the camera's close-in until the partner starts to grow;
  // released, the hold drains twice as fast. The screen fades to black, the scene's changes go,
  // and the field fades back in with the partner as it was.
  void holdCancel(bool down) { parts_.cancel.down = down; }
  // How full the hold is, 0 to 1, while the scene can be stopped; nothing otherwise.
  [[nodiscard]] std::optional<float> cancelPrompt() const;
  // Whether the scene can still be stopped: skip_evolution then answers to confirm only.
  [[nodiscard]] bool stoppable() const { return parts_.cancel.heldScene; }

  // Skip the evolution (an engine improvement, play/session/PlaySession.hpp: SkipEvolutionSetting):
  // the scene ends at once, as its own end leaves it (the scenery, the camera and the map's sounds
  // back, the new form drawn idle); the evolution itself, done by the session before the scene, is
  // the same. Nothing while no scene runs.
  void skip();

private:
  // Whether the scene takes the event: a new form's starts it, the one of the held evolution it
  // applied is its own.
  bool takeEvent(const game::partner::PartnerEvent& event);
  void start(const std::string& target);
  // partnerTickEvolving sub state 1: the field holds the player with the game time stopped and the
  // partner walks up to it; once it is near, glow().
  void approach(float seconds);
  // getEvoSequenceState (main/evl.c:77): the partner stands idle where it got to, the scene's
  // sounds, and tickEvoSequenceLoading's first wait.
  void glow();
  void step();

  EvolutionParts parts_;
};

} // namespace dwe::app
