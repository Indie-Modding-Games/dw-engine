#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <ShopJobRulesPanel.hpp>

#include <format>
#include <string>

#include "autotest/steps/Steps.hpp"
#include "battle/screen/BattleScreen.hpp"
#include "core/ui/Messages.hpp"
#include "curling/match/CurlingHud.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "story_text_rows.hpp"

namespace dwe::app {
namespace {

// win_after: ends a fight that has lasted the step's seconds with battle_win(""), once its intro is
// over.
void winLongFight(const StepContext& context) {
  const AutotestHost& host = context.host;
  StepProgress& progress = context.progress;
  const std::optional<double> winAfter = context.step.wait.winAfter;
  const bool fighting =
      host.ui->isVisible(BattleDocument) && context.setting("battle.phase") != "end";
  if (!winAfter || !fighting) {
    progress.battleSince = -1.0;
    progress.battleWon = false;
    return;
  }
  if (progress.battleSince < 0.0) {
    progress.battleSince = context.now;
  }
  // battle_win only takes once the fight runs: during the intro it finds no fight and does nothing,
  // so a short wait ends the fight as its intro ends.
  if (progress.battleWon || context.now - progress.battleSince < *winAfter ||
      host.scripts == nullptr || context.setting("battle.phase") != "fight") {
    return;
  }
  progress.battleWon = true;
  core::logInfo("autotest: the fight lasted {:.0f} s; ending it with battle_win", *winAfter);
  if (auto ran = host.scripts->runString("battle_win(\"\")", "autotest"); !ran) {
    context.fail(ran.error().message);
  }
}

// As a player through a long scene: each page of the story's textbox and each line of a fight's
// end box (battle_ui.c: handleBattleEndBox) takes a confirm; the fight itself plays.
void confirmScene(const StepContext& context) {
  const ui::Ui& ui = *context.host.ui;
  const bool battle = ui.isVisible(BattleDocument);
  const bool endBox = battle && context.setting("battle.phase") == "end";
  // A selection (its cursor shows) is the route's to answer, unless it asks for `answer`: confirm
  // takes the entry under the cursor.
  const std::string cursor = context.setting("story_textbox.cursor_row");
  const bool selecting = cursor != "-1" && cursor != "-";
  // The shop job's counter and rules open over the customer's last line: what they take is the
  // route's to press (a confirm there would sell at the row under the cursor).
  const bool counter = ui.isVisible(ShopHaggleDocument) || ui.isVisible(ShopJobRulesDocument);
  const bool textbox = !battle && !counter && (!selecting || context.step.wait.answer) &&
                       ui.isVisible(StoryTextboxDocument);
  // The stones game: confirm answers its question and takes each stone, its aim and its power.
  const bool curling = ui.isVisible(CurlingHudDocument);
  if ((!endBox && !textbox && !curling) ||
      context.now - context.progress.lastAnswer <= AnswerSeconds) {
    return;
  }
  context.progress.lastAnswer = context.now;
  if (context.device() == AutotestDevice::Mouse && textbox && context.host.renderer != nullptr) {
    // With the mouse a page takes a click on the scene above the box, as a player clicks: never a
    // walk order while the box holds the player.
    const rhi::Extent extent = context.host.renderer->targetExtent();
    constexpr float AboveTheBox = 0.3F;
    context.controls.clickAt(
        {static_cast<float>(extent.width) / 2.0F, static_cast<float>(extent.height) * AboveTheBox});
  } else {
    context.controls.tap(context.pressDevice(), "confirm");
  }
}

} // namespace

bool runWait(const StepContext& context) {
  const AutotestStep& step = context.step;
  const double waited = context.now - context.progress.start;
  if (step.wait.confirm && context.host.ui != nullptr) {
    confirmScene(context);
    winLongFight(context);
  }
  if (waited < step.wait.seconds || context.ticks - context.progress.startTick < step.ticks) {
    return false;
  }
  const std::string unmet = unmetCondition(context.host, step.until);
  if (unmet.empty()) {
    return true;
  }
  if (waited > step.timeout) {
    context.fail(std::format("{} after {:.0f} s; {}", unmet, step.timeout,
                             whereThePlayerIs(context.host.scene)));
  }
  return false;
}

bool runWhen(const StepContext& context) {
  if (const std::string unmet = unmetCondition(context.host, context.step.until); !unmet.empty()) {
    core::logInfo("{}", core::formatMessage(messages::WhenNotRun, context.index + 1,
                                            context.step.block, unmet));
    context.progress.skipBlock = true;
  }
  return true;
}

bool runScript(const StepContext& context) {
  if (context.host.scripts == nullptr) {
    context.fail("the game has no scripts");
    return false;
  }
  if (auto ran = context.host.scripts->runString(context.step.text, "autotest"); !ran) {
    context.fail(ran.error().message);
    return false;
  }
  return true;
}

bool runScriptIf(const StepContext& context) {
  if (const std::string unmet = unmetCondition(context.host, context.step.until); !unmet.empty()) {
    core::logInfo("{}", core::formatMessage(messages::ScriptIfNotRun, context.index + 1, unmet));
    return true;
  }
  return runScript(context);
}

} // namespace dwe::app
