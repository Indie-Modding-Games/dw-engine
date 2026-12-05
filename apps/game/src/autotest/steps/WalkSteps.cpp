#include <CoreLog.hpp>
#include <FieldGrid.hpp>
#include <InputKeys.hpp>
#include <MapDocument.hpp>

#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <vector>

#include "autotest/steps/Steps.hpp"
#include "battle/screen/BattleScreen.hpp"
#include "inventory/field_items/FieldItemsScreen.hpp"
#include "story_text_rows.hpp"
#include "tournament_bracket_screen.hpp"

namespace dwe::app {
namespace {

// The stick aims at the next waypoint of the path once this close to the current one: about a tick
// of running.
constexpr float WaypointReach = 20.0F;
// Eight key directions follow a line less closely than a stick.
constexpr float KeyWaypointReach = 40.0F;
// How long a stuck walk pushes at an angle to its aim.
constexpr double UnstickSeconds = 0.5;
// A walk that moves less than this in StallSeconds plans its path again.
constexpr float ProgressDistance = 30.0F;
constexpr double StallSeconds = 1.5;
// How long a walk waits between two confirms of a pickup notice it ran into.
constexpr double NoticeConfirmSeconds = 0.5;

const game::field::Field& fieldOf(const StepContext& context) {
  return context.host.scene->field();
}

// The cells a walk heads for: those with the trigger, or the one under the point.
std::vector<assets::CollisionCell> goalCells(const assets::MapCollision& collision,
                                             const AutotestStep& step) {
  std::vector<assets::CollisionCell> goals;
  if (step.point) {
    goals.push_back(assets::collisionCellAt({step.point->x, 0.0F, step.point->y}));
    return goals;
  }
  for (const assets::CollisionCell cell : assets::MapCollision::cells()) {
    if (collision.trigger(cell) == step.walkTo.trigger) {
      goals.push_back(cell);
    }
  }
  return goals;
}

void planPath(const StepContext& context) {
  const game::field::Field& field = fieldOf(context);
  const AutotestStep& step = context.step;
  WalkProgress& walk = context.progress.walk;
  const assets::MapCollision& collision = field.terrain().collision();
  walk.path = game::field::findPath(collision, field.actors().host().state().position, goalCells(collision, step),
                                    field.rules().player.radius, [&](assets::CollisionCell cell) {
                                      const std::int32_t value =
                                          collision.trigger(cell).value_or(0);
                                      return !field.triggers().keepsOff(value) || value == step.walkTo.trigger;
                                    });
  // A walk to a point ends on it, not on the centre of its cell.
  if (step.point && !walk.path.empty()) {
    walk.path.emplace_back(step.point->x, walk.path.back().y, step.point->y);
  }
  walk.clickBackoff = 0;
  // Planning is the driver's work, not the game's: its frame stays out of the steady frame times.
  context.host.stats->skipNext(1);
}

// Whether the walk is over, with the movement released: arrived through the warp or at the point,
// or stopped on the way as the step asks. Nothing while it goes on.
std::optional<bool> walkOver(const StepContext& context) {
  const game::field::Field& field = fieldOf(context);
  const AutotestStep& step = context.step;
  const AutotestWalk& walk = step.walkTo;
  bool arrived = context.host.scene->queries().mapSerial() != context.progress.mapSerial;
  if (!walk.trigger && step.point) {
    // A walk to a point stays on its map: the same point on the map behind an exit is not it.
    if (arrived) {
      context.fail(std::format("left the map on the way to the point; {}",
                               whereThePlayerIs(context.host.scene)));
      return false;
    }
    const glm::vec3 position = field.actors().host().state().position;
    arrived = std::hypot(position.x - step.point->x, position.z - step.point->y) <= walk.radius;
  }
  if (arrived) {
    context.controls.releaseMovement();
    return true;
  }
  if (field.transition().mapChangePending()) {
    context.controls.releaseMovement();
    return walk.stopOnWarp;
  }
  const ui::Ui& ui = *context.host.ui;
  // A tournament's step cell (call_routine 6) takes the player to the arena: its board or its
  // first match shows instead.
  if (walk.stopOnScene && (field.stage().holds().heldByScript() || ui.isVisible(TournamentBracketDocument) ||
                           ui.isVisible(BattleDocument))) {
    context.controls.releaseMovement();
    return true;
  }
  // The story lock keeps the exit closed and says so in the dialog: the player stays on the map.
  if (walk.stopOnClosed && ui.isVisible("dialog")) {
    context.controls.releaseMovement();
    return true;
  }
  return std::nullopt;
}

// Free exploration asks where to go: the route answers in the chooser (wait for it shown, then
// menu_select). The chooser of another cell on the way (the path steps back onto the cell the
// player stayed on) is declined, as a player who stays, and the walk goes on.
bool answerChooser(const StepContext& context, const game::field::DestinationChoice& choice) {
  const std::optional<std::int32_t> trigger = context.step.walkTo.trigger;
  if (!trigger || choice.cell == *trigger) {
    return true;
  }
  if (context.now - context.progress.lastAnswer > AnswerSeconds) {
    context.progress.lastAnswer = context.now;
    context.controls.tap(context.pressDevice(), "cancel");
  }
  return false;
}

// An encounter on the way, which comes when timing says (a wild one walks up, talks and starts a
// fight): with `encounters`, the walk stops, confirms the dialogue's pages, lets the fight play out
// (pressing through its end box), and plans again from where the player is after it. Its time stays
// out of the timeout.
void waitOutEncounter(const StepContext& context) {
  StepProgress& progress = context.progress;
  const ui::Ui& ui = *context.host.ui;
  if (progress.walk.walked < 0.0) {
    progress.walk.walked = context.now - progress.start;
    const glm::vec3 position = fieldOf(context).actors().host().state().position;
    core::logInfo("autotest: an encounter at ({:.0f}, {:.0f}); waiting it out", position.x,
                  position.z);
  }
  progress.start = context.now - progress.walk.walked;
  const bool battle = ui.isVisible(BattleDocument);
  // The fight's end box types each of its lines on a press (battle_ui.c: handleBattleEndBox).
  const bool endBox = battle && context.setting("battle.phase") == "end";
  const bool textbox = !battle && ui.isVisible(StoryTextboxDocument);
  if (context.step.walkTo.winEncounters && !progress.walk.encounterWon &&
      context.host.scripts != nullptr && battle && context.setting("battle.phase") == "fight") {
    progress.walk.encounterWon = true;
    if (auto ran = context.host.scripts->runString("battle_win(\"\")", "autotest"); !ran) {
      context.fail(ran.error().message);
      return;
    }
  }
  if ((endBox || textbox) && context.now - progress.lastAnswer > AnswerSeconds) {
    progress.lastAnswer = context.now;
    context.controls.tap(context.pressDevice(), "confirm");
  }
}

void planAfterEncounter(const StepContext& context, glm::vec3 position) {
  WalkProgress& walk = context.progress.walk;
  core::logInfo("autotest: the encounter is over; planning again");
  walk.walked = -1.0;
  walk.encounterWon = false;
  walk.lastPosition = position;
  walk.lastProgress = context.now;
  walk.lastClick = -1.0;
  planPath(context);
}

// A ground item on the way opens its pickup notice and the field waits (the original
// checkItemPickup): the walk confirms it, as a player would, and goes on.
void confirmPickupNotice(const StepContext& context) {
  WalkProgress& walk = context.progress.walk;
  walk.lastProgress = context.now;
  if (context.now - walk.lastNoticeConfirm <= NoticeConfirmSeconds) {
    return;
  }
  walk.lastNoticeConfirm = context.now;
  core::logInfo("autotest: a pickup notice on the way; confirming it");
  if (context.device() == AutotestDevice::Gamepad) {
    context.controls.button(platform::GamepadButton::South, true);
    context.controls.button(platform::GamepadButton::South, false, TapTicks);
  } else {
    context.controls.key(input::keys::Return, true);
    context.controls.key(input::keys::Return, false, TapTicks);
  }
}

// Whether the walk has not moved for a while, when it plans its path again.
bool stalled(const StepContext& context, glm::vec3 position) {
  WalkProgress& walk = context.progress.walk;
  if (groundDistance(position, walk.lastPosition) > ProgressDistance) {
    walk.lastPosition = position;
    walk.lastProgress = context.now;
    return false;
  }
  if (context.now - walk.lastProgress <= StallSeconds) {
    return false;
  }
  core::logInfo("autotest: stuck at ({:.0f}, {:.0f}); planning again", position.x, position.z);
  walk.lastProgress = context.now;
  walk.lastClick = -1.0;
  ++context.progress.attempts;
  planPath(context);
  return true;
}

// The next waypoint is done when reached, or when the one after it is nearer than it is to that one
// (passed).
void dropPassedWaypoints(std::vector<glm::vec3>& path, glm::vec3 position, float reach) {
  while (path.size() > 1 &&
         (groundDistance(position, path[0]) <= reach ||
          groundDistance(position, path[1]) < groundDistance(path[0], path[1]))) {
    path.erase(path.begin());
  }
}

// Up on the stick walks along the camera's ground forward, right along its right
// (game::field::FieldInput).
glm::vec2 stickTowards(const game::field::Field& field, glm::vec3 aim) {
  const float length = std::hypot(aim.x, aim.z);
  if (length <= 1e-3F) {
    return glm::vec2{0.0F};
  }
  const glm::vec3 forward = field.stage().camera().forward();
  const glm::vec2 direction{aim.x / length, aim.z / length};
  const glm::vec2 right{-forward.z, forward.x};
  return {glm::dot(direction, right), glm::dot(direction, glm::vec2{forward.x, forward.z})};
}

// Stuck on a wall (eight key directions cannot follow every line): push for a moment at an angle to
// the aim, to one side and then the other, so the collision slides the player along the wall.
void pushAside(const StepContext& context, glm::vec2 stick) {
  constexpr std::array<float, 4> Turns{0.785F, -0.785F, 1.571F, -1.571F};
  const std::size_t attempt = static_cast<std::size_t>(context.progress.attempts) % Turns.size();
  assert(attempt < Turns.size());
  const float turn = Turns[attempt];
  WalkProgress& walk = context.progress.walk;
  walk.unstick = glm::vec2{(stick.x * std::cos(turn)) - (stick.y * std::sin(turn)),
                           (stick.x * std::sin(turn)) + (stick.y * std::cos(turn))};
  walk.unstickUntil = context.now + UnstickSeconds;
}

// Follows the path with the device: clicks with the mouse, the stick or the keys otherwise.
bool followPath(const StepContext& context, glm::vec3 position) {
  const bool stuck = stalled(context, position);
  WalkProgress& walk = context.progress.walk;
  if (walk.path.empty()) {
    context.fail(std::format("no path any more; {}", whereThePlayerIs(context.host.scene)));
    return false;
  }
  const AutotestDevice device = context.device();
  dropPassedWaypoints(walk.path, position,
                      device == AutotestDevice::Keyboard ? KeyWaypointReach : WaypointReach);
  if (device == AutotestDevice::Mouse) {
    walkWithMouse(context);
    return false;
  }
  glm::vec2 stick = stickTowards(fieldOf(context), walk.path.front() - position);
  if (stuck) {
    pushAside(context, stick);
  }
  if (context.now < walk.unstickUntil) {
    stick = walk.unstick;
  }
  context.controls.steer(device, stick, context.step.walkTo.walk);
  return false;
}

bool begin(const StepContext& context, glm::vec3 position) {
  WalkProgress& walk = context.progress.walk;
  context.progress.begun = true;
  walk.lastPosition = position;
  walk.lastProgress = context.now;
  planPath(context);
  if (walk.path.empty()) {
    context.fail(std::format("no path from ({:.0f}, {:.0f}) in {}", position.x, position.z,
                             fieldOf(context).terrain().mapId()));
    return false;
  }
  return true;
}

} // namespace

bool runWalkTo(const StepContext& context) {
  if (context.device() == AutotestDevice::Gamepad && !context.ensureGamepad()) {
    return false;
  }
  const game::field::Field& field = fieldOf(context);
  const glm::vec3 position = field.actors().host().state().position;
  if (!context.progress.begun && !begin(context, position)) {
    return false;
  }
  if (const std::optional<bool> over = walkOver(context)) {
    return *over;
  }
  const ui::Ui& ui = *context.host.ui;
  if (const auto& choice = field.triggers().exploration().choice()) {
    context.controls.releaseMovement();
    return answerChooser(context, *choice);
  }
  if (context.step.walkTo.encounters && (field.stage().holds().heldByScript() || ui.isVisible(BattleDocument))) {
    context.controls.releaseMovement();
    waitOutEncounter(context);
    return false;
  }
  if (context.progress.walk.walked >= 0.0) {
    planAfterEncounter(context, position);
  }
  if (ui.isVisible(FieldItemNoticeDocument)) {
    context.controls.releaseMovement();
    confirmPickupNotice(context);
    return false;
  }
  return followPath(context, position);
}

} // namespace dwe::app
