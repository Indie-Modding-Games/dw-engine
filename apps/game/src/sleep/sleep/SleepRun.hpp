#pragma once

#include <dwe/game/field/rules.hpp>
#include <dwe/ui/ui.hpp>

#include <optional>

#include "game_saves.hpp"
#include "sleep/sleep/SleepField.hpp"

namespace dwe::session {
class GameSession;
} // namespace dwe::session

namespace dwe::app {

// The sleep's course behind SleepScreen (partner.c: partnerTickSleep, main_menu.c: the sleep
// menu): its phases, the fades, the save it offers and the co-op guest's wait for the world.
class SleepRun {
public:
  // The session and the UI must outlive this object; `transition` is the field's.
  SleepRun(session::GameSession& session, ui::Ui& ui,
           const game::field::TransitionRules& transition);

  [[nodiscard]] SleepPhase phase() const { return state_.phase; }
  // How much the sleep's fade takes away from the screen, from 0 (nothing) to 1 (black).
  [[nodiscard]] float fadeLevel() const;
  void tick(double seconds);
  void tickField(FieldFeature& scene, float seconds,
                 const std::optional<session::SoundCue>& arrived);
  void sleep();
  void wake();
  void sleepOnly();
  void sleepAndSave();
  bool answerDialog(const ui::UiValue& answer);
  void update(bool fieldIdle);

private:
  struct Deps {
    session::GameSession* session;
    ui::Ui* ui;
    game::field::TransitionRules transition;
  };
  struct State {
    SleepPhase phase = SleepPhase::Awake;
    double fadeSeconds = 0.0;
    // Whether the session put the partner to bed, so that the fade in wakes it up.
    bool asleep = false;
    // Whether the sleep menu's dialog is on screen, so its answer is this screen's.
    bool dialogShown = false;
    bool fieldIdle = false;
    std::optional<bool> canSleep;
    std::optional<double> waitShown;
  };

  void setPhase(SleepPhase phase);
  void fallAsleep();
  void follow(const SaveStep& step);
  void startFadeIn();
  void wakeNow();

  Deps deps_;
  GameSaves saves_;
  SleepField field_;
  State state_;
};

} // namespace dwe::app
