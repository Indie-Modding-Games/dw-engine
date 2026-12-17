#include "sleep/sleep/SleepRun.hpp"

#include <CareRules.hpp>
#include <CoreLog.hpp>
#include <FieldFeature.hpp>
#include <FieldRules.hpp>
#include <GameSession.hpp>
#include <ScreenSettings.hpp>
#include <SessionActivities.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <variant>

#include "common.hpp"
#include "core/ui/Messages.hpp"
#include "flow/title/TitleScreen.hpp"
#include "sleep/sleep/SleepScreen.hpp"

namespace dwe::app {
namespace {

// fade.c: fadeToBlack and fadeFromBlack step the shade by shadeMax / (frames + 1) per frame.
std::int32_t shadeStep(const game::field::TransitionRules& rules, std::int32_t frames) {
  return rules.shadeMax / (frames + 1);
}

const char* sleepPhaseName(std::uint8_t phase) {
  constexpr std::array<const char*, 8> Names{
      "awake",     "fading out", "menu",     "fading in",
      "fade tail", "walking up", "settling", "waiting for the world"};
  return phase < Names.size() ? Names.at(phase) : "?";
}

// As the field's fades: the frame counter starts at 1, and a little slack lets ticks adding up to a
// frame's length land on that frame despite rounding.
std::int32_t fadeFrameOf(const game::field::TransitionRules& transition, double seconds) {
  constexpr double Slack = 1e-3;
  return 1 + static_cast<std::int32_t>(
                 std::floor((seconds / static_cast<double>(transition.frameSeconds)) + Slack));
}

bool canSleepNow(SleepPhase phase, const session::GameSession& session, bool fieldIdle) {
  return fieldIdle && phase == SleepPhase::Awake && session.activities().canSleep();
}

// A co-op guest's wait for the world's morning, in the sleep menu while it lasts.
void publishWait(ui::Ui& ui, const session::GameSession& session, SleepPhase phase,
                 std::optional<double>& shown) {
  std::optional<double> seconds;
  if (phase == SleepPhase::WaitingWorld) {
    seconds = std::ceil(session.world().secondsAheadOfWorld().value_or(-1.0));
  }
  if (seconds == shown) {
    return;
  }
  const bool started = seconds.has_value() && !shown.has_value();
  const bool ended = !seconds.has_value() && shown.has_value();
  shown = seconds;
  ui.setSetting(SleepWaitSecondsSetting, seconds.value_or(-1.0));
  if (started) {
    ui.setSetting(SleepWaitingSetting, true);
    ui.show(SleepMenuDocument, true);
  } else if (ended) {
    ui.setSetting(SleepWaitingSetting, false);
    ui.hide(SleepMenuDocument);
  }
}

} // namespace

SleepRun::SleepRun(session::GameSession& session, ui::Ui& ui,
                   const game::field::TransitionRules& transition)
    : deps_{.session = &session, .ui = &ui, .transition = transition},
      saves_(session.saves().slots(),
             [&session](game::save::SlotId slot) { return session.saves().save(slot); }),
      field_(session.rules().partnerRules().care.sleep.scene) {
  ui.setSetting("save.last_result", std::string{});
}

float SleepRun::fadeLevel() const {
  const game::partner::SleepFade& fade = deps_.session->rules().partnerRules().care.sleep.fade;
  switch (state_.phase) {
  case SleepPhase::FadingOut:
  case SleepPhase::Menu:
  case SleepPhase::WaitingWorld: {
    // fade.c: renderFadeOut adds its step to the shade the last fade in left, and goes on drawing
    // until the fade in replaces it.
    const std::int32_t start =
        game::field::fadeInShade(deps_.transition, deps_.transition.fadeInFrames);
    const std::int32_t shade = std::min(
        deps_.transition.shadeMax, start + (shadeStep(deps_.transition, fade.outFrames) *
                                            fadeFrameOf(deps_.transition, state_.fadeSeconds)));
    return game::field::shadeDarkness(deps_.transition, shade);
  }
  case SleepPhase::FadingIn:
  case SleepPhase::FadeTail: {
    game::field::TransitionRules in = deps_.transition;
    in.shadeStep = shadeStep(deps_.transition, fade.inFrames);
    return game::field::shadeDarkness(
        in, game::field::fadeInShade(in, fadeFrameOf(deps_.transition, state_.fadeSeconds)));
  }
  case SleepPhase::Awake:
  case SleepPhase::WalkingUp:
  case SleepPhase::Settling:
    break;
  }
  return 0.0F;
}

void SleepRun::tickField(FieldFeature& scene, float seconds,
                         const std::optional<session::SoundCue>& arrived) {
  switch (field_.tick(scene, seconds, state_.phase, arrived, *deps_.session)) {
  case SleepField::Change::Settling:
    setPhase(SleepPhase::Settling);
    break;
  case SleepField::Change::FadingOut:
    setPhase(SleepPhase::FadingOut);
    state_.fadeSeconds = 0.0;
    break;
  case SleepField::Change::None:
    break;
  }
}

void SleepRun::tick(double seconds) {
  // The pause menu does not open over a sleep.
  if (sleepHoldsPlayer(state_.phase) && deps_.ui->isVisible(MenuDocument)) {
    deps_.ui->hide(MenuDocument);
  }
  if (state_.phase == SleepPhase::Awake || state_.phase == SleepPhase::WalkingUp ||
      state_.phase == SleepPhase::Settling) {
    return;
  }
  state_.fadeSeconds += seconds;
  if (state_.phase == SleepPhase::WaitingWorld) {
    if (!deps_.session->world().aheadOfWorld()) {
      startFadeIn();
    }
    publishWait(*deps_.ui, *deps_.session, state_.phase, state_.waitShown);
    return;
  }
  const game::partner::SleepFade& fade = deps_.session->rules().partnerRules().care.sleep.fade;
  const std::int32_t frame = fadeFrameOf(deps_.transition, state_.fadeSeconds);
  if (state_.phase == SleepPhase::FadingOut && frame >= fade.outFrames) {
    // partner.c: partnerTickSleep sleeps once FADE_OUT_CURRENT passes 39.
    fallAsleep();
  } else if (state_.phase == SleepPhase::FadingIn && frame >= fade.controlFrame) {
    // partner.c: partnerTickSleep gives control back once FADE_IN_CURRENT passes 34, and only then
    // runs the wake-up evolution and the game time.
    setPhase(SleepPhase::FadeTail);
    field_.release();
    if (std::exchange(state_.asleep, false)) {
      core::logDebug("[port:save] partnerTickSleep (partner.c:354): awake at frame {}", frame);
      deps_.session->activities().wakeUp();
    }
  } else if (state_.phase == SleepPhase::FadeTail && frame > fade.inFrames) {
    setPhase(SleepPhase::Awake);
  }
}

void SleepRun::sleep() {
  if (canSleepNow(state_.phase, *deps_.session, state_.fieldIdle)) {
    deps_.ui->hide(MenuDocument);
    setPhase(SleepPhase::WalkingUp);
    field_.hold();
  }
}

void SleepRun::wake() {
  if (state_.phase == SleepPhase::WaitingWorld) {
    deps_.session->activities().wakeEarly();
    wakeNow();
  }
}

void SleepRun::sleepOnly() {
  deps_.ui->hide(SleepMenuDocument);
  startFadeIn();
}

void SleepRun::sleepAndSave() {
  deps_.ui->hide(SleepMenuDocument);
  follow(saves_.save({.home = deps_.session->saves().homeSlot(),
                      .started = deps_.session->saves().playthroughStarted()}));
}

bool SleepRun::answerDialog(const ui::UiValue& answer) {
  if (state_.phase != SleepPhase::Menu || !state_.dialogShown) {
    return false;
  }
  const bool* yes = std::get_if<bool>(&answer);
  deps_.ui->hide(DialogDocument);
  state_.dialogShown = false;
  follow(saves_.answer(yes != nullptr && *yes));
  return true;
}

void SleepRun::update(bool fieldIdle) {
  // game_menu.c: setSleepDisabled greys out the menu's Sleep unless the partner is sleepy
  // (partner_impl.c:1037-1039, and on waking at 1209); here it follows canSleep each frame.
  state_.fieldIdle = fieldIdle;
  const bool enabled = canSleepNow(state_.phase, *deps_.session, fieldIdle);
  if (state_.canSleep != enabled) {
    state_.canSleep = enabled;
    deps_.ui->setSetting("pause_menu.sleep_enabled", enabled);
  }
}

void SleepRun::fallAsleep() {
  if (auto slept = deps_.session->activities().fallAsleep(
          {.hasPillow = false, .area = deps_.session->field().areaResponse()});
      !slept) {
    core::logWarning(messages::SleepFailed, slept.error().message);
    startFadeIn();
    return;
  }
  state_.asleep = true;
  core::logDebug("[port:save] partnerTickSleep (partner.c:325): asleep at frame {}, home slot {}",
                 fadeFrameOf(deps_.transition, state_.fadeSeconds),
                 deps_.session->saves().homeSlot().has_value());
  // Without a slot the playthrough cannot be saved, so there is nothing to ask.
  if (deps_.session->saves().homeSlot() && deps_.session->saves().slots() != nullptr) {
    // partner.c:338: the sleep's save menu plays on as a story game (MAIN_STATE 1).
    deps_.session->progress().resumeStory();
    setPhase(SleepPhase::Menu);
    deps_.ui->show(SleepMenuDocument, true);
  } else {
    startFadeIn();
  }
}

void SleepRun::follow(const SaveStep& step) {
  core::logDebug("[port:save] tickMainMenu (main_menu.c): sleep menu save: result {}, dialog {}",
                 step.result ? saveResultName(*step.result) : "pending",
                 step.dialog ? step.dialog->text : std::string{"none"});
  if (step.result) {
    deps_.ui->setSetting("save.last_result", std::string{saveResultName(*step.result)});
  }
  if (step.dialog) {
    screens::publish(*deps_.ui, dialogSettings(*step.dialog), "dialog.revision");
    deps_.ui->show(DialogDocument, true);
    state_.dialogShown = true;
  } else if (step.result == SaveResult::Saved) {
    startFadeIn();
  } else {
    setPhase(SleepPhase::Menu);
    deps_.ui->show(SleepMenuDocument, true);
  }
}

void SleepRun::setPhase(SleepPhase phase) {
  core::logDebug("[port:save] partnerTickSleep (partner.c:320-362): sleep {} -> {}",
                 sleepPhaseName(static_cast<std::uint8_t>(state_.phase)),
                 sleepPhaseName(static_cast<std::uint8_t>(phase)));
  state_.phase = phase;
  publishWait(*deps_.ui, *deps_.session, state_.phase, state_.waitShown);
}

void SleepRun::startFadeIn() {
  // A guest's partner sleeps until the world's morning (apps/docs/architecture/coop-training.md
  // §5).
  if (state_.asleep && state_.phase != SleepPhase::WaitingWorld &&
      deps_.session->world().aheadOfWorld()) {
    setPhase(SleepPhase::WaitingWorld);
    return;
  }
  wakeNow();
}

void SleepRun::wakeNow() {
  setPhase(SleepPhase::FadingIn);
  state_.fadeSeconds = 0.0;
  field_.wake();
}

} // namespace dwe::app
