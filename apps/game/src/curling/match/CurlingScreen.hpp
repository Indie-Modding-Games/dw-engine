#pragma once

#include <Curling.hpp>
#include <CurlingAdapter.hpp>
#include <GameSession.hpp>
#include <StoryPorts.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <utility>

#include "CurlingHud.hpp"
#include "CurlingStage.hpp"
#include "play/PlayEvents.hpp"

namespace dwe::input {
class InputState;
} // namespace dwe::input

namespace dwe::app {

class FieldFeature;

// The stones game the story starts (call_partner_routine 1: kar.c, the KAR overlay): the match runs
// instead of the field at the original's 20 frames a second, the camera goes where the match sends
// it, and the scores, the prompt and the power gauge show on a document. The stones are KARRING's
// objects: on the ice, in a hand, or in the racks at the screen's sides.
// A curling cup's match: the rival and where both scores go, the player's first.
struct CurlingCupMatch {
  game::curling::Opponent opponent = game::curling::Opponent::Penguinmon;
  std::function<void(const std::array<std::int32_t, 2>&)> done;
};

class CurlingScreen {
public:
  // The adapter, the session, the UI and the sound (nullptr: silent) must outlive this object.
  // events: where the match's end is published (PartnerSceneEnded); nullptr publishes nothing.
  CurlingScreen(session::CurlingAdapter& curling, session::GameSession& session, ui::Ui& ui,
                game::story::SoundPort* sound, modules::EventBus* events);

  // KAR_start: a match from the start. False when there is none to play (no rules), logged.
  // With `cup` it is a curling cup's match (CurlingCupRunner): the story neither waits nor hears
  // of it, and its scores go to the cup.
  bool start(FieldFeature& scene, std::optional<CurlingCupMatch> cup = std::nullopt);
  [[nodiscard]] bool active() const { return running_; }
  // Once per engine tick: the arrows and the confirm button, kept until a match frame reads them.
  void press(const input::InputState& input);
  // One logic tick.
  void tick(FieldFeature& scene, double seconds);

private:
  void frame(FieldFeature& scene);
  void follow(FieldFeature& scene, const game::curling::CurlingEvent& event);
  void stopRolling();
  void end(FieldFeature& scene);

  session::CurlingAdapter* curling_;
  session::GameSession* session_;
  game::story::SoundPort* sound_;
  // The rolling sound's voices while a thrown stone slides (MAIN_D_80135228).
  std::optional<std::int64_t> rolling_;
  CurlingStage stage_;
  CurlingHud hud_;
  modules::EventBus* events_;
  bool running_ = false;
  std::optional<CurlingCupMatch> cup_;
  double frameSeconds_ = 0.0;
  // What the buttons did since the last match frame.
  game::curling::CurlingButtons buttons_;
};

} // namespace dwe::app
