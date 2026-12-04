#pragma once

#include <CommandId.hpp>
#include <RouteTable.hpp>
#include <dwe/game/field/rules.hpp>
#include <dwe/session/field_items_adapter.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/ui/ui.hpp>

#include <cstdint>
#include <optional>
#include <string_view>

#include "commands/SharedCommandTargets.hpp"
#include "field_scene.hpp"
#include "game_saves.hpp"
#include "sleep_steps.hpp"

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
              const game::field::TransitionRules& transition);

  // Whether the player waits on a sleep: the field and the game time wait meanwhile.
  [[nodiscard]] bool active() const;

  [[nodiscard]] bool waitsForWorld() const { return phase_ == Phase::WaitingWorld; }

  // Whether the field still moves, without the player: the partner walks up, the two play their
  // clips, and the screen fades out and in (partner.c: partnerTickSleep runs in the field's state).
  [[nodiscard]] bool fieldRuns() const;

  // How much the sleep's fade takes away from the screen, from 0 (nothing) to 1 (black).
  [[nodiscard]] float fadeLevel() const;

  void tick(double seconds);

  // While the field runs for the sleep: ticks it with no input and the game time stopped, plays the
  // player's and the partner's clips, with `arrived`'s sound once the partner is beside the player,
  // and gives the two back to the field with the player's control.
  void tickField(FieldScene& scene, float seconds, const std::optional<session::SoundCue>& arrived);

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
  void sleep();
  void wake();
  void sleepOnly();
  void sleepAndSave();
  [[nodiscard]] bool menuUp() const { return phase_ == Phase::Menu; }
  [[nodiscard]] bool shutsMenu() const { return phase_ != Phase::Awake; }
  // The sleep's save question while it is asked (DialogAnswerOrder::Sleep); false otherwise.
  bool answerDialog(const ui::UiValue& answer) override;

  // Once per frame: tells the pause menu whether the partner can sleep. `fieldIdle` is whether the
  // pause menu could open over the field (tamer.c: no battle, no fade).
  void update(bool fieldIdle);

private:
  // Settling: the player's and the partner's clips before the fade out (SleepSteps). FadeTail: the
  // player has control back, and the fade in draws its last frames. WaitingWorld: a co-op guest's
  // dark screen until the world's morning.
  enum class Phase : std::uint8_t {
    Awake,
    FadingOut,
    Menu,
    FadingIn,
    FadeTail,
    WalkingUp,
    Settling,
    WaitingWorld
  };

  [[nodiscard]] std::int32_t fadeFrame() const;
  [[nodiscard]] bool canSleep(bool fieldIdle) const;
  void setPhase(Phase phase);
  void fallAsleep();
  void showMenu();
  void follow(const SaveStep& step);
  void startFadeIn();
  void wakeNow();
  void publishWait();
  void apply(FieldScene& scene, const SleepSteps::Order& order);

  session::GameSession* session_;
  ui::Ui* ui_;
  game::field::TransitionRules transition_;
  GameSaves saves_;
  Phase phase_ = Phase::Awake;
  // Whether the next tickField holds the field for the sleep and sends the partner to the player.
  bool holdPending_ = false;
  SleepSteps steps_;
  // What the next tickField does to the field: show the partner standing for the fade in, and give
  // the player and the partner back with control.
  bool wakePending_ = false;
  bool releasePending_ = false;
  double fadeSeconds_ = 0.0;
  // Whether the session put the partner to bed, so that the fade in wakes it up.
  bool asleep_ = false;
  // Whether the sleep menu's dialog is on screen, so its answer is this screen's.
  bool dialogShown_ = false;
  bool fieldIdle_ = false;
  std::optional<bool> canSleep_;
  std::optional<double> waitShown_;
};

} // namespace dwe::app
