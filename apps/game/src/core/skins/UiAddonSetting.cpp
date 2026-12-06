#include "UiAddonSetting.hpp"

#include <CommandId.hpp>
#include <CoreError.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <LocalizationCatalog.hpp>
#include <UiContract.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <ranges>
#include <set>
#include <utility>
#include <variant>

#include "core/ui/Messages.hpp"
#include "story/commands/StoryCommands.hpp"

namespace dwe::app {

std::string startUiAddon(bool safe, const std::optional<std::string>& saved) {
  if (safe || !saved || saved->empty()) {
    return std::string{ui::DefaultUiId};
  }
  return *saved;
}

namespace {

// The contract screen of the hidden developer menu
// (packages/content/packs/ui/contract/dev_menu.yaml).
constexpr std::string_view DevMenuScreen = "dev_menu";

// The battle's commands (battle_screen.hpp) and the window each one works in.
enum class BattleWindow : std::uint8_t { None, Fight, Bag, End };

BattleWindow battleWindowOf(std::string_view command) {
  using contract::CommandId;
  const std::optional<CommandId> id = contract::commandIdOf(command);
  if (!id) {
    return BattleWindow::None;
  }
  switch (*id) {
  case CommandId::BattleCommand:
  case CommandId::BattleCharge:
  case CommandId::BattleBagOpen:
    return BattleWindow::Fight;
  case CommandId::BattleBagClose:
    return BattleWindow::Bag;
  case CommandId::BattleClose:
  case CommandId::BattleEndCount:
  case CommandId::BattleEndCounted:
    return BattleWindow::End;
  default:
    return BattleWindow::None;
  }
}

// The hidden developer menu's entries, and the commands that open it from other screens, stay
// out of an addon's reach whatever the contract adds to them.
bool developerOnly(const ui::UiContractEntry& entry) {
  return entry.screen == DevMenuScreen || entry.name.contains(DevMenuScreen);
}

} // namespace

BattleWindows battleWindowsOf(const ui::UiFrame& ui) {
  if (ui.setting("battle.active") != ui::UiValue{true}) {
    return {};
  }
  const ui::UiValue phase = ui.setting("battle.phase");
  const bool fight = phase == ui::UiValue{std::string{"fight"}};
  return {.fight = fight,
          .bag = fight && ui.setting("battle.bag.open") == ui::UiValue{true},
          .end = phase == ui::UiValue{std::string{"end"}}};
}

bool addonMaySend(std::string_view command, BattleWindows battle) {
  switch (battleWindowOf(command)) {
  case BattleWindow::Fight:
    if (!battle.fight) {
      return false;
    }
    break;
  case BattleWindow::Bag:
    if (!battle.bag) {
      return false;
    }
    break;
  case BattleWindow::End:
    if (!battle.end) {
      return false;
    }
    break;
  case BattleWindow::None:
    break;
  }
  static const std::set<std::string, std::less<>> declared = [] {
    std::set<std::string, std::less<>> names;
    for (const ui::UiContractEntry& entry : contract::gameUiContract()) {
      const bool sendable =
          entry.kind == ui::UiContractKind::Command || entry.kind == ui::UiContractKind::Option;
      if (sendable && !developerOnly(entry)) {
        names.emplace(entry.name);
      }
    }
    return names;
  }();
  return declared.contains(command);
}

std::vector<ui::FoundUiAddon>
withLeftOutArchives(std::vector<ui::FoundUiAddon> found,
                    std::span<const content::LeftOutUiAddonArchive> archives) {
  for (const content::LeftOutUiAddonArchive& archive : archives) {
    if (!archive.shadowed) {
      found.push_back(
          ui::FoundUiAddon{.folder = archive.folder, .addon = core::fail(archive.reason)});
    }
  }
  return found;
}

UiAddonChanger::UiAddonChanger(ui::Ui& ui, UserSettings& settings,
                               std::optional<std::filesystem::path> settingsFile,
                               std::vector<ui::FoundUiAddon> found, bool safe,
                               modules::LoadReport* report)
    : ui_{&ui}, saved_{.settings = &settings, .file = std::move(settingsFile)}, safe_{safe},
      use_{ui, std::move(found), report} {
  // The battle's commands only in their windows; the story's, the naming box's and the dialog's
  // only while their box waits for them.
  ui_->setAddonCommandFilter([ui = ui_](std::string_view command) {
    const std::optional<contract::CommandId> id = contract::commandIdOf(command);
    return addonMaySend(command, battleWindowsOf(*ui)) &&
           (!id || storyCommandInWindow(*id, storyWindowsOf(*ui)));
  });
}

void UiAddonChanger::start() {
  if (safe_) {
    core::logInfo("{}", messages::SafeUiOn);
  }
  use_.notice().problem.clear();
  use_.useUi(startUiAddon(safe_, saved_.settings->ui.uiAddon));
  use_.usePlugins(!safe_ && saved_.settings->ui.uiPlugins.value_or(true));
  finish();
}

void UiAddonChanger::Saved::save() const {
  if (file) {
    saveUserSettings(*file, *settings);
  }
}

void UiAddonChanger::changePlugins(bool on) {
  if (safe_) {
    core::logWarning("{}", messages::SafeUiNoPlugins);
    return;
  }
  saved_.settings->ui.uiPlugins = on;
  saved_.save();
  ui_->setSetting(UiPluginsSetting, on);
  pending_.plugins = on;
}

void UiAddonChanger::reload() {
  pending_.ui = ui_->uiAddon().empty() ? std::string{ui::DefaultUiId} : std::string{ui_->uiAddon()};
  pending_.plugins = use_.pluginsOn();
}

void UiAddonChanger::changeUi(const std::string& id) {
  if (safe_ || std::ranges::find(use_.catalog().offered, id) == use_.catalog().offered.end()) {
    core::logWarning(messages::UnknownUiAddon, id);
    return;
  }
  saved_.settings->ui.uiAddon = id;
  saved_.save();
  // The row shows the pick at once; it goes on as the menu closes.
  ui_->setSetting(UiAddonSetting, id);
  pending_.ui = id;
}

void UiAddonChanger::update(double seconds) {
  if (use_.fallBackIfFailing()) {
    finish();
  }
  if ((pending_.ui || pending_.plugins) && !ui_->capturesInput()) {
    use_.notice().problem.clear();
    if (pending_.ui) {
      use_.useUi(*std::exchange(pending_.ui, std::nullopt));
    }
    if (pending_.plugins) {
      use_.usePlugins(*std::exchange(pending_.plugins, std::nullopt));
    }
    finish();
  }
  UiAddonNotice& notice = use_.notice();
  if (notice.left > 0.0) {
    notice.left -= seconds;
    if (notice.left <= 0.0) {
      ui_->hide(UiNoticeDocument);
    }
  }
}

void UiAddonChanger::finish() {
  publish();
  if (UiAddonNotice& notice = use_.notice(); !notice.problem.empty()) {
    notice.left = UiNoticeSeconds;
    ui_->hide(UiNoticeDocument);
    ui_->show(UiNoticeDocument);
  }
}

void UiAddonChanger::publish() {
  std::string offered;
  const UiAddonCatalog& catalog = use_.catalog();
  for (const std::string& id : catalog.offered) {
    offered += (offered.empty() ? "" : " ") + id;
  }
  ui_->setSetting(UiAddonsSetting, offered);
  for (const ui::UiAddon& addon : catalog.addons) {
    ui_->setSetting(std::string{UiAddonNamePrefix} + addon.id, addon.name);
  }
  ui_->setSetting(UiAddonSafeSetting, safe_);
  ui_->setSetting(UiAddonProblemSetting, use_.notice().problem);
  ui_->setSetting(UiPluginsSetting, use_.pluginsOn());
  ui_->setSetting(UiPluginsCountSetting, static_cast<double>(catalog.plugins.size()));
  ui_->setSetting(UiAddonSetting, ui_->uiAddon().empty() ? std::string{ui::DefaultUiId}
                                                         : std::string{ui_->uiAddon()});
}

} // namespace dwe::app
