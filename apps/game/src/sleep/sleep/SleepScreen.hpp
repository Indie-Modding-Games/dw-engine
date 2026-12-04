#pragma once

#include <CommandId.hpp>
#include <RouteTable.hpp>

#include <optional>
#include <string_view>

#include "commands/SharedCommandTargets.hpp"
#include "sleep/sleep/SleepRun.hpp"

namespace dwe::app {

inline constexpr std::string_view SleepMenuDocument = "sleep_menu";
// A co-op guest's wait for the world's morning: seconds left, -1 while the world's clock stands.
inline constexpr std::string_view SleepWaitingSetting = "sleep_menu.waiting";
inline constexpr std::string_view SleepWaitSecondsSetting = "sleep_menu.wait_seconds";

// The pause menu's Sleep (apps/docs/architecture/save-and-load.md, 3.6), as partner.c's
// partnerTickSleep: the partner walks up to the player, the player plays its clip, the partner
// yawns and lies down (SleepSteps), the screen fades to black, the partner sleeps until morning,
// the sleep menu offers to save to the playthrough's slot, and the screen fades back in on the
// partner standing; the partner wakes up, and may evolve, when the player gets control back. The
// game time waits meanwhile, and so does the field while the sleep menu is up; the player has no
// control.
class SleepScreen final : public DialogAnswerTarget {
public:
  // The session and the UI must outlive this object; `transition` is the field's.
  SleepScreen(session::GameSession& session, ui::Ui& ui,
              const game::field::TransitionRules& transition)
      : run_(session, ui, transition) {}

  // Whether the player waits on a sleep: the field and the game time wait meanwhile.
  [[nodiscard]] bool active() const { return sleepHoldsPlayer(run_.phase()); }

  [[nodiscard]] bool waitsForWorld() const { return run_.phase() == SleepPhase::WaitingWorld; }

  // Whether the field still moves, without the player: the partner walks up, the two play their
  // clips, and the screen fades out and in (partner.c: partnerTickSleep runs in the field's state).
  [[nodiscard]] bool fieldRuns() const;

  // How much the sleep's fade takes away from the screen, from 0 (nothing) to 1 (black).
  [[nodiscard]] float fadeLevel() const { return run_.fadeLevel(); }

  void tick(double seconds) { run_.tick(seconds); }

  // While the field runs for the sleep: ticks it with no input and the game time stopped, plays the
  // player's and the partner's clips, with `arrived`'s sound once the partner is beside the player,
  // and gives the two back to the field with the player's control.
  void tickField(FieldFeature& scene, float seconds,
                 const std::optional<session::SoundCue>& arrived) {
    run_.tickField(scene, seconds, arrived);
  }

  static constexpr std::string_view Name = "sleep";
  // The pause menu's sleep, the early wake, and the sleep menu's choices while it is up; the game's
  // menu stays shut until the fade in ends (fade.c: FADE_PROTECTION).
  static constexpr auto routes() {
    using contract::CommandId;
    using S = SleepScreen;
    return routing::commands(
        routing::on<CommandId::Sleep>(&S::sleep), routing::on<CommandId::SleepWake>(&S::wake),
        routing::on<CommandId::SleepOnly>(&S::sleepOnly, routing::when<&S::menuUp>),
        routing::on<CommandId::SleepAndSave>(&S::sleepAndSave, routing::when<&S::menuUp>),
        routing::hold<CommandId::OpenMenu>(routing::when<&S::shutsMenu>));
  }
  void sleep() { run_.sleep(); }
  void wake() { run_.wake(); }
  void sleepOnly() { run_.sleepOnly(); }
  void sleepAndSave() { run_.sleepAndSave(); }
  [[nodiscard]] bool menuUp() const { return run_.phase() == SleepPhase::Menu; }
  [[nodiscard]] bool shutsMenu() const { return run_.phase() != SleepPhase::Awake; }
  // The sleep's save question while it is asked (DialogAnswerOrder::Sleep); false otherwise.
  bool answerDialog(const ui::UiValue& answer) override { return run_.answerDialog(answer); }

  // Once per frame: tells the pause menu whether the partner can sleep. `fieldIdle` is whether the
  // pause menu could open over the field (tamer.c: no battle, no fade).
  void update(bool fieldIdle) { run_.update(fieldIdle); }

private:
  SleepRun run_;
};

} // namespace dwe::app
