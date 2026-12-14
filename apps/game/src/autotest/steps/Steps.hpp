#pragma once

#include <Ui.hpp>

#include <vector>

#include "autotest/StepContext.hpp"

namespace dwe::app {

// The step families: each runs its step for one frame and says whether it is done. One that fails
// says so through StepContext::fail.

// How often a step answers what stops it: the pages of the story's textbox (confirm), a chooser of
// another cell (cancel).
inline constexpr double AnswerSeconds = 1.0;

// WaitSteps.cpp: wait, when, script and script_if.
bool runWait(const StepContext& context);
bool runWhen(const StepContext& context);
bool runScript(const StepContext& context);
bool runScriptIf(const StepContext& context);

// CheckSteps.cpp: expect_setting, expect_range, remember, expect_change, expect_text_fits and
// expect_clear.
bool runExpectSetting(const StepContext& context);
bool runExpectRange(const StepContext& context);
bool runRemember(const StepContext& context);
bool runShow(const StepContext& context);
bool runExpectChange(const StepContext& context);
bool runTextFit(const StepContext& context);
bool runClear(const StepContext& context);
// Logs the texts that do not fit and counts them as a failed check.
void reportTextOverflows(const StepContext& context, std::vector<ui::Ui::TextOverflow> overflows);

// WalkSteps.cpp: walk_to with the keys or the stick.
bool runWalkTo(const StepContext& context);

// MouseSteps.cpp: click and hover, and walk_to's clicks with the mouse.
bool runClick(const StepContext& context);
void walkWithMouse(const StepContext& context);

// MenuSteps.cpp: menu and menu_select.
bool runMenu(const StepContext& context);
bool runMenuSelect(const StepContext& context);

// WindowSteps.cpp: screenshot, remember_frame, expect_frame, resize and fullscreen.
bool runScreenshot(const StepContext& context);
bool runFrame(const StepContext& context);
bool runResize(const StepContext& context);

// ControlSteps.cpp: press, release, tap, axis and hold.
bool runControl(const StepContext& context);
bool runHold(const StepContext& context);

} // namespace dwe::app
