#include <array>
#include <format>
#include <string_view>

#include "autotest/steps/Steps.hpp"
#include "common.hpp"

namespace dwe::app {
namespace {

// The other documents menu_select picks from while they are open: the battle screen, the partner's
// menu, free exploration's chooser, the title screen's slot list, the save dialog, the sleep
// menu, the shop, the item keeper, the new game's rules, mode and randomizer and the boot's skin
// picker.
constexpr std::array<std::string_view, 12> ScreenDocuments{
    "partner_menu",   "battle",        "destination_choice",  "dialog",
    "save_slots",     "sleep_menu",    "shop_menu",           "item_keeper",
    "new_game_rules", "new_game_mode", "new_game_randomizer", "skin_picker"};

// menu_select's tries per direction when it looks for the entry with the keys or the stick, on a
// page and on a page with tabs.
constexpr int DownTries = 14;
constexpr int UpTries = 24;
constexpr int TabDownTries = 36;
constexpr int TabUpTries = 72;
constexpr int RightTries = 36;
constexpr int MaxTries = 48;
constexpr int MaxTabSteps = 4;

// The menu menu_select picks from: the pause menu while it is open (over the title too, as its
// options), then the main menu, then the battle screen or the partner's menu; the pause menu when
// none is open, so the step says so.
std::string_view shownMenu(const ui::UiScreens& ui) {
  if (ui.isVisible(MenuDocument)) {
    return MenuDocument;
  }
  if (ui.isVisible(MainMenuDocument)) {
    return MainMenuDocument;
  }
  for (const std::string_view document : ScreenDocuments) {
    if (ui.isVisible(document)) {
      return document;
    }
  }
  return MenuDocument;
}

// The menu with the mouse: the HUD's menu button opens it, a right click backs out of it as cancel
// does.
void clickMenu(const StepContext& context) {
  if (context.step.flag) {
    const auto button = context.host.ui->elementCenter("hud", "menu-button");
    if (!button) {
      context.fail("the HUD has no menu-button");
      return;
    }
    context.controls.clickAt({button->x, button->y});
    return;
  }
  const rhi::Extent extent = context.host.renderer->targetExtent();
  context.controls.clickAt(
      {static_cast<float>(extent.width) / 2.0F, static_cast<float>(extent.height) / 2.0F},
      platform::MouseButton::Right);
}

void selectWithMouse(const StepContext& context, std::string_view menu) {
  const ui::Ui& ui = *context.host.ui;
  StepProgress& progress = context.progress;
  const auto center = ui.elementCenter(menu, context.step.text);
  // A row of another tab of a page with tabs (the options) is not there until its tab shows: the
  // key glyph after the tabs shows the next one.
  constexpr int MouseTabTries = 4;
  const auto nextTab = ui.elementCenter(menu, "tabs-next-key");
  if (!center && nextTab && ui.elementShown(menu, "tabs-next-key") &&
      progress.attempts < MouseTabTries) {
    context.controls.clickAt({nextTab->x, nextTab->y});
    ++progress.attempts;
    return;
  }
  if (!center) {
    context.fail("the menu has no such entry");
    return;
  }
  if (center->x <= 0.0F && center->y <= 0.0F) {
    return; // not laid out yet
  }
  context.controls.clickAt({center->x, center->y});
  progress.phase = 1;
}

// The direction to step the focus in: down, then up, then right, then left, for longer on a page
// with tabs.
std::string_view focusDirection(int attempts, bool tabbed) {
  if (attempts < (tabbed ? TabDownTries : DownTries)) {
    return "down";
  }
  if (attempts < (tabbed ? TabUpTries : UpTries)) {
    return "up";
  }
  if (attempts < RightTries) {
    return "right";
  }
  return "left";
}

void selectWithKeys(const StepContext& context, std::string_view menu) {
  const ui::Ui& ui = *context.host.ui;
  StepProgress& progress = context.progress;
  const AutotestDevice device = context.device();
  if (ui.focusedElementId(menu) == context.step.text) {
    context.controls.tap(device, "confirm");
    progress.phase = 1;
    return;
  }
  const bool tabbed = ui.elementShown(menu, "menu-tabs");
  if (tabbed && !ui.elementCenter(menu, context.step.text)) {
    if (progress.tabSteps >= MaxTabSteps) {
      context.fail("no tab of the page has it");
      return;
    }
    context.controls.tap(device, "tab_next");
    ++progress.tabSteps;
    progress.attempts = 0;
    return;
  }
  if (progress.attempts >= (tabbed ? TabUpTries : MaxTries)) {
    context.fail(std::format("cannot focus it; the focus is on '{}'", ui.focusedElementId(menu)));
    return;
  }
  context.controls.tap(device, focusDirection(progress.attempts, tabbed));
  ++progress.attempts;
}

} // namespace

bool runMenu(const StepContext& context) {
  StepProgress& progress = context.progress;
  const AutotestDevice device = context.device();
  if (context.host.ui->isVisible(MenuDocument) == context.step.flag) {
    return true;
  }
  if (device == AutotestDevice::Gamepad && !context.ensureGamepad()) {
    return false;
  }
  constexpr double RetrySeconds = 1.0;
  constexpr int MaxMenuTries = 6;
  // A tap toggles the menu, so the next one waits until the last had time to show.
  if (progress.lastTry >= 0.0 && context.now - progress.lastTry < RetrySeconds) {
    return false;
  }
  if (progress.attempts >= MaxMenuTries) {
    context.fail(std::format("the menu did not {} after {} tries",
                             context.step.flag ? "open" : "close", MaxMenuTries));
    return false;
  }
  ++progress.attempts;
  progress.lastTry = context.now;
  if (device != AutotestDevice::Mouse) {
    context.controls.tap(device, context.step.flag ? "menu" : "cancel");
  } else {
    clickMenu(context);
  }
  return false;
}

bool runMenuSelect(const StepContext& context) {
  if (context.progress.phase == 1) {
    return true;
  }
  const std::string_view menu = shownMenu(*context.host.ui);
  if (!context.host.ui->isVisible(menu)) {
    context.fail("the menu is not open");
    return false;
  }
  const AutotestDevice device = context.device();
  if (device == AutotestDevice::Mouse) {
    selectWithMouse(context, menu);
  } else if (device != AutotestDevice::Gamepad || context.ensureGamepad()) {
    selectWithKeys(context, menu);
  }
  return false;
}

} // namespace dwe::app
