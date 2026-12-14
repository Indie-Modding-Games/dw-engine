#include "loop/PlayStep.hpp"

#include "common.hpp"
#include "loop/MenuTick.hpp"
#include "net/CoopLink.hpp"
#include "play/session/PlaySession.hpp"
#include "state_trace.hpp"
#include "walk_control.hpp"

namespace dwe::app {

void PlayStep::onTick(modules::TickPhase phase) {
  if (phase != modules::TickPhase::Simulation || state_.tickHeld) {
    return;
  }
  PlaySession* play = deps_.flow.playing();
  // clock.c: tickPlaytime runs every frame the game loop runs, under the menus and in battles
  // and not under the pause or a movie, which return before.
  if (play != nullptr) {
    play->countPlayTime(TickSeconds / state_.ticksPerTick);
  }
  const PlayerCommands commands = sample(play);
  if (play == nullptr) {
    return;
  }
  press(*play);
  const std::vector<GuestFieldIntent> guestIntents =
      deps_.coop.playSync().before(play, commands, state_.ticksRun);
  play->tick(commands, guestIntents);
  deps_.coop.playSync().after(play, state_.ticksRun);
  if (deps_.tools.trace) {
    deps_.tools.trace->write(play->traceFrame(state_.ticksRun, deps_.input));
  }
}

PlayerCommands PlayStep::sample(PlaySession* play) {
  PlayerCommands commands;
  WalkOrder walk;
  input::Vector2 move{0.0F, 0.0F};
  bool clickWalksAway = false;
  // A click walks the player only while the mouse is the walk control and nothing holds him (a
  // talk, a battle, a gym course, a screen). Elsewhere the click belongs to whatever is in
  // front (a page, a menu, an option) and must not start a walk once it closes.
  const bool pointerWalks = play != nullptr &&
                            deps_.settings.walkControl().control() == WalkControl::Mouse &&
                            !deps_.ui.capturesInput() && play->walksByPointer();
  if (!pointerWalks) {
    deps_.mouse.release();
  }
  if (play != nullptr && (!deps_.ui.capturesInput() || deps_.touch.dsPanel.panelWalks()) &&
      !deps_.menu.pauseBox().paused()) {
    move = deps_.input.vector("move_left", "move_right", "move_up", "move_down");
    // Up gives a negative y; the field's y points away from the camera.
    walk = walkOrderOf(
        deps_.settings.walkControl().control(),
        {.keys = {move.x, -move.y},
         .clicked = pointerWalks ? deps_.mouse.take() : std::nullopt,
         .steered = pointerWalks
                        ? deps_.mouse.steer(
                              play->scene(),
                              glm::vec2{static_cast<float>(deps_.renderer.targetExtent().width),
                                        static_cast<float>(deps_.renderer.targetExtent().height)})
                        : std::nullopt});
    // A route's click on the ground walks there whatever walks the player (Autotest).
    if (deps_.autotest && !walk.moveTarget) {
      walk.moveTarget = deps_.autotest->takeWalkOrder();
    }
    clickWalksAway = walk.moveTarget &&
                     !MouseSteering::pressesInPlace(
                         *walk.moveTarget, play->scene().field().actors().host().state().position);
    const ui::UiValue sprint = deps_.ui.setting(SprintSetting);
    deps_.players.localController().sample(deps_.input, walk, move, clickWalksAway,
                                           !std::holds_alternative<bool>(sprint) ||
                                               std::get<bool>(sprint));
    commands = deps_.players.next(HostPlayerId, state_.ticksRun).value_or(PlayerCommands{});
    play->pressStory(commands, deps_.input);
  } else {
    deps_.mouse.release();
    if (play != nullptr) {
      deps_.players.localController().neutral();
      commands = deps_.players.next(HostPlayerId, state_.ticksRun).value_or(PlayerCommands{});
    }
  }
  return commands;
}

void PlayStep::press(PlaySession& session) {
  PlaySession* play = &session;
  // The battle's document holds the input, but not the finisher's button nor the quick
  // battle's switch.
  if (play->battleSpeedMoment().fighting && deps_.input.wasPressed(BattleSpeedAction)) {
    deps_.settings.battleSpeed().press();
  }
  play->pressBattle(deps_.input);
  deps_.coop.playSync().press(deps_.input, *play);
  play->pressItemKeeper(deps_.input);
  play->pressPartnerMenu(deps_.input);
  play->pressDestinationChoice(deps_.input);
  play->pressCurling(deps_.input);
}

} // namespace dwe::app
