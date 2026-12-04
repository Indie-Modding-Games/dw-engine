#pragma once

#include <dwe/assets/digimon_table.hpp>
#include <dwe/core/math.hpp>
#include <dwe/game/evolution/rules.hpp>
#include <dwe/game/partner/events.hpp>
#include <dwe/session/evolution_adapter.hpp>
#include <dwe/session/fishing_adapter.hpp>
#include <dwe/session/game_session.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "evolution/scene/EvolutionEffects.hpp"
#include "evolution_notice.hpp"
#include "evolving_bubble.hpp"
#include "field_scene.hpp"
#include "scene_sounds.hpp"

namespace dwe::app {

// Whether the evolution scene runs (true or false), for the test routes: an evolution's values are
// set once its scene has ended.
inline constexpr std::string_view EvolutionActiveSetting = "evolution.active";

struct EvolutionSceneDesc {
  session::GameSession* session = nullptr;
  FieldScene* scene = nullptr;
  // The sizes of the forms (DIGIMON_DATA radius and height); nullptr keeps the partner's size.
  const assets::DigimonTable* species = nullptr;
  // Whose ruleset has the scene (EvolutionAdapter::sceneRules); without one, or without a scene in
  // it, a new form is drawn at once. It also holds the evolutions a scene may stop.
  session::EvolutionAdapter* evolution = nullptr;
  // The length of one frame of the original (field rules, transition.frame_seconds).
  float frameSeconds = 0.0F;
  // The map's fishing, which stops while the scene runs (partnerTickEvolving); nullptr for none.
  session::FishingAdapter* fishing = nullptr;
};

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
  [[nodiscard]] bool active() const { return phase_ != Phase::Idle; }

  // The frame of the evolving bubble over the partner (evolving_bubble.hpp), 1 to 51, or 0 while
  // it is not drawn. It hangs over the form the field draws (drawnSpecies), as the original's over
  // the entity that has not changed yet.
  [[nodiscard]] std::int32_t bubbleFrame() const {
    return phase_ == Phase::Gathering ? evolvingBubbleFrame(frame_) : 0;
  }
  // The form the field draws now: the old one until the scene shows the new one.
  [[nodiscard]] const std::string& drawnSpecies() const { return drawn_; }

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
  void holdCancel(bool down) { cancelDown_ = down; }
  // How full the hold is, 0 to 1, while the scene can be stopped; nothing otherwise.
  [[nodiscard]] std::optional<float> cancelPrompt() const;
  // Whether the scene can still be stopped: skip_evolution then answers to confirm only.
  [[nodiscard]] bool stoppable() const { return heldScene_; }

  // Skip the evolution (an engine improvement, play/session/PlaySession.hpp: SkipEvolutionSetting):
  // the scene ends at once, as its own end leaves it (the scenery, the camera and the map's sounds
  // back, the new form drawn idle); the evolution itself, done by the session before the scene, is
  // the same. Nothing while no scene runs.
  void skip();

private:
  // The original's states: the partner's walk up to the player (partnerTickEvolving sub state 1),
  // the two waits of tickEvoSequenceLoading, then EVL_tickEvoSequence's 0 (dimming), 1 (camera),
  // 2 (burst), 3 (camera back) and 4 (the last clip).
  enum class Phase : std::uint8_t {
    Idle,
    Approaching,
    Glowing,
    Gathering,
    Dimming,
    Closing,
    Bursting,
    Restoring,
    Finishing,
    Cancelling
  };

  // A form's sizes in the original's units.
  struct Size {
    float radius = 0.0F;
    float height = 0.0F;
  };

  // Where the camera circling the partner stands and looks.
  struct Orbit {
    glm::vec3 eye{0.0F};
    glm::vec3 target{0.0F};
  };

  void start(const std::string& target);
  // partnerTickEvolving sub state 1: the field holds the player with the game time stopped and the
  // partner walks up to it; once it is near, glow().
  void approach(float seconds);
  // The field's map change and fade in go on under the scene, as the original draws its fades on
  // every frame: the screen never stays black for the whole scene.
  void runFieldFade(float seconds);
  // getEvoSequenceState (main/evl.c:77): the partner stands idle where it got to, the scene's
  // sounds, and tickEvoSequenceLoading's first wait.
  void glow();
  void step();
  void stepClosing();
  void stepBursting();
  void restore();
  void finish();
  // The window in which the hold stops the scene.
  [[nodiscard]] bool cancelWindow() const;
  // One frame of the hold; whether it filled and the scene now stops.
  bool stepCancelHold();
  // The held evolution goes on: the partner becomes the new form.
  void commitHeld();
  void stepCancelling();
  void setPhase(Phase phase);
  // A sound of the scene's bank, kept until stopSounds (sound.c: playSound2).
  void playSound(std::int32_t sound);
  // sound.c: stopSound: every sound the scene still plays stops.
  void stopSounds();
  void drawNewForm();
  [[nodiscard]] Size sizeOf(std::string_view species) const;
  // The partner's size on the scene's frame: the old form's, then growing to the new one's.
  [[nodiscard]] Size grownSize() const;
  // EVL_calculateCameraVectors: the camera circling the partner at the current angle.
  [[nodiscard]] Orbit orbitAt(Size size) const;
  void showCamera();
  // The effects' frame: their objects tick, then the stage takes their primitives, the bones they
  // draw themselves and the palette's lift.
  void showEffects();
  void playEffectSounds();

  session::GameSession* session_;
  FieldScene* scene_;
  const assets::DigimonTable* species_;
  session::EvolutionAdapter* evolution_;
  session::FishingAdapter* fishing_;
  // The scene's rules as they were when it started: a tuned ruleset changes the next scene. Only
  // read while the scene is active, which start() sets after copying them.
  game::evolution::EvolutionSceneRules rules_;
  double frameSeconds_;

  Phase phase_ = Phase::Idle;
  std::int32_t frame_ = 0;
  double pendingSeconds_ = 0.0;
  // The form the field draws, and the one the scene ends on.
  std::string drawn_;
  std::string target_;
  FieldStage stage_;
  std::int32_t orbitAngle_ = 0;
  // The map camera when the scenery went (EVL_D_800688E8, DRAWING_OFFSET, VIEWPORT_DISTANCE).
  glm::vec3 mapEye_{0.0F};
  glm::vec3 mapTarget_{0.0F};
  glm::mat4 mapProjection_{1.0F};
  float mapFocalLength_ = 1.0F;
  // The scene's camera (GS_VIEWPOINT): where it stands and looks, its projection distance, how far
  // the picture drops and how far it has moved from the map's off-centre projection to a centred
  // one (DRAWING_OFFSET to 160, 120), from 0 to 1.
  Orbit camera_;
  float focalLength_ = 1.0F;
  float drop_ = 0.0F;
  float recentre_ = 0.0F;
  // Whether the next approach tick holds the field and sends the partner to the player: on the
  // scene's first tick, once a care scene the evolution came from has let the field go.
  bool approachPending_ = false;
  // Whether the scene holds the field for care (the walk), to let it go at the end.
  bool heldField_ = false;
  // The burst clip ends in the ready one (EVL_tickEvoSequence's first check).
  bool burstClipPlaying_ = false;
  std::int32_t waitFrames_ = 0;
  // The breaking body, the rays, flashes and squares (evl.c's objects).
  EvolutionEffects effects_;
  // Each scene rolls its effects from its own seed.
  std::uint32_t effectSeed_ = 0;
  // The scene's sounds: the burst's two loop until the roar stops them (evl.c:504, stopSound).
  HeldSceneSounds sounds_;
  // Hold to cancel: the scene shows an evolution the session holds, the control's state, the
  // frames held and the frames of the fade out once full.
  bool heldScene_ = false;
  bool cancelDown_ = false;
  CancelHold cancelHold_;
  std::int32_t cancelFade_ = 0;
};

} // namespace dwe::app
