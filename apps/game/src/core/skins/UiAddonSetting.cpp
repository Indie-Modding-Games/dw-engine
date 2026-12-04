#include "UiAddonSetting.hpp"

#include <CommandId.hpp>
#include <UiContract.hpp>
#include <dwe/core/error.hpp>
#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>
#include <dwe/localization/catalog.hpp>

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

std::string reasonText(std::string_view key, std::string name) {
  const std::array arguments{localization::TextArgument{.name = "name", .value = std::move(name)}};
  return localization::tr(key, arguments);
}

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

BattleWindows battleWindowsOf(const ui::Ui& ui) {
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
      report_{report} {
  catalog_.offered.emplace_back(ui::DefaultUiId);
  for (ui::FoundUiAddon& addon : found) {
    if (!addon.addon) {
      core::logWarning(messages::UnreadableUiAddon, addon.folder, addon.addon.error().message);
      const std::size_t slash = addon.folder.rfind('/');
      catalog_.unreadable.insert_or_assign(
          addon.folder.substr(slash == std::string::npos ? 0 : slash + 1),
          addon.addon.error().message);
      continue;
    }
    if (addon.addon->type == ui::UiAddonType::Plugin) {
      catalog_.plugins.push_back(std::move(*addon.addon));
      continue;
    }
    catalog_.offered.push_back(addon.addon->id);
    catalog_.addons.push_back(std::move(*addon.addon));
  }
  // The battle's commands only in their windows; the story's, the naming box's and the dialog's
  // only while their box waits for them.
  ui_->setAddonCommandFilter([ui = ui_](std::string_view command) {
    const std::optional<contract::CommandId> id = contract::commandIdOf(command);
    return addonMaySend(command, battleWindowsOf(*ui)) &&
           (!id || storyCommandInWindow(*id, storyWindowsOf(*ui)));
  });
}

const ui::UiAddon* UiAddonChanger::Catalog::find(std::string_view id) const {
  const auto found = std::ranges::find(addons, id, &ui::UiAddon::id);
  return found == addons.end() ? nullptr : &*found;
}

void UiAddonChanger::start() {
  if (safe_) {
    core::logInfo("{}", messages::SafeUiOn);
  }
  notice_.problem.clear();
  useUi(startUiAddon(safe_, saved_.settings->ui.uiAddon));
  usePlugins(!safe_ && saved_.settings->ui.uiPlugins.value_or(true));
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
  pending_.plugins = pluginsOn_;
}

void UiAddonChanger::changeUi(const std::string& id) {
  if (safe_ || std::ranges::find(catalog_.offered, id) == catalog_.offered.end()) {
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
  fallBackIfFailing();
  if ((pending_.ui || pending_.plugins) && !ui_->capturesInput()) {
    notice_.problem.clear();
    if (pending_.ui) {
      useUi(*std::exchange(pending_.ui, std::nullopt));
    }
    if (pending_.plugins) {
      usePlugins(*std::exchange(pending_.plugins, std::nullopt));
    }
    finish();
  }
  if (notice_.left > 0.0) {
    notice_.left -= seconds;
    if (notice_.left <= 0.0) {
      ui_->hide(UiNoticeDocument);
    }
  }
}

void UiAddonChanger::addProblem(std::string problem) {
  notice_.problem += (notice_.problem.empty() ? "" : " ") + std::move(problem);
}

void UiAddonChanger::useUi(const std::string& id) {
  std::string problem;
  std::string reason;
  if (id == ui::DefaultUiId) {
    ui_->useDefaultUi();
  } else if (const ui::UiAddon* addon = catalog_.find(id); addon == nullptr) {
    const auto unreadable = catalog_.unreadable.find(id);
    if (unreadable != catalog_.unreadable.end()) {
      problem = unreadable->second;
      reason = reasonText(UnreadableUiAddonKey, id);
    } else {
      problem = core::formatMessage(messages::MissingUiAddon, id);
      reason = reasonText(MissingUiAddonKey, id);
    }
  } else {
    // Put on again from its files: a reload reads what changed.
    ui_->useDefaultUi();
    if (auto used = ui_->useUiAddon(*addon); !used) {
      problem = used.error().message;
      reason = reasonText(BrokenUiAddonKey, addon->name);
    }
  }
  if (!problem.empty()) {
    fallBack(id, std::move(problem), std::move(reason));
  }
  failuresAtStart_ = ui_->uiAddonFailures();
}

void UiAddonChanger::fallBack(std::string_view id, std::string problem, std::string reason) {
  core::logWarning(messages::UiAddonFellBack, id, problem);
  ui_->useDefaultUi();
  addProblem(std::move(reason));
  if (report_ != nullptr) {
    report_->add(modules::Reference::UiAddon, id, problem);
  }
}

void UiAddonChanger::fallBackIfFailing() {
  const std::string id{ui_->uiAddon()};
  if (id.empty() || ui_->uiAddonFailures() < failuresAtStart_ + UiAddonFailuresBeforeFallback) {
    return;
  }
  const ui::UiAddon* addon = catalog_.find(id);
  notice_.problem.clear();
  fallBack(id, std::string{messages::UiAddonKeptFailing},
           reasonText(FailingUiAddonKey, addon != nullptr ? addon->name : id));
  finish();
}

void UiAddonChanger::usePlugins(bool on) {
  // Off and on again: a reload reads what changed.
  ui_->removeUiPlugins();
  pluginsOn_ = on;
  if (!on) {
    return;
  }
  for (const ui::UiAddon& plugin : catalog_.plugins) {
    if (auto added = ui_->addUiPlugin(plugin); !added) {
      core::logWarning(messages::UiPluginLeftOut, plugin.id, added.error().message);
      addProblem(reasonText(BrokenUiPluginKey, plugin.name));
    }
  }
}

void UiAddonChanger::finish() {
  publish();
  if (!notice_.problem.empty()) {
    notice_.left = UiNoticeSeconds;
    ui_->hide(UiNoticeDocument);
    ui_->show(UiNoticeDocument);
  }
}

void UiAddonChanger::publish() {
  std::string offered;
  for (const std::string& id : catalog_.offered) {
    offered += (offered.empty() ? "" : " ") + id;
  }
  ui_->setSetting(UiAddonsSetting, offered);
  for (const ui::UiAddon& addon : catalog_.addons) {
    ui_->setSetting(std::string{UiAddonNamePrefix} + addon.id, addon.name);
  }
  ui_->setSetting(UiAddonSafeSetting, safe_);
  ui_->setSetting(UiAddonProblemSetting, notice_.problem);
  ui_->setSetting(UiPluginsSetting, pluginsOn_);
  ui_->setSetting(UiPluginsCountSetting, static_cast<double>(catalog_.plugins.size()));
  ui_->setSetting(UiAddonSetting, ui_->uiAddon().empty() ? std::string{ui::DefaultUiId}
                                                         : std::string{ui_->uiAddon()});
}

} // namespace dwe::app
