#include "core/skins/UiAddonUse.hpp"

#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <LocalizationCatalog.hpp>

#include <algorithm>
#include <array>
#include <utility>

#include "core/skins/UiAddonSetting.hpp"
#include "core/ui/Messages.hpp"

namespace dwe::app {

namespace {

std::string reasonText(std::string_view key, std::string name) {
  const std::array arguments{localization::TextArgument{.name = "name", .value = std::move(name)}};
  return localization::tr(key, arguments);
}

} // namespace

const ui::UiAddon* UiAddonCatalog::find(std::string_view id) const {
  const auto found = std::ranges::find(addons, id, &ui::UiAddon::id);
  return found == addons.end() ? nullptr : &*found;
}

void UiAddonNotice::add(std::string reason) {
  problem += (problem.empty() ? "" : " ") + std::move(reason);
}

UiAddonUse::UiAddonUse(ui::UiAddonHost& ui, std::vector<ui::FoundUiAddon> found,
                       modules::LoadReport* report)
    : ui_{&ui}, report_{report} {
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
}

void UiAddonUse::useUi(const std::string& id) {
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

void UiAddonUse::fallBack(std::string_view id, std::string problem, std::string reason) {
  core::logWarning(messages::UiAddonFellBack, id, problem);
  ui_->useDefaultUi();
  notice_.add(std::move(reason));
  if (report_ != nullptr) {
    report_->add(modules::Reference::UiAddon, id, problem);
  }
}

bool UiAddonUse::fallBackIfFailing() {
  const std::string id{ui_->uiAddon()};
  if (id.empty() || ui_->uiAddonFailures() < failuresAtStart_ + UiAddonFailuresBeforeFallback) {
    return false;
  }
  const ui::UiAddon* addon = catalog_.find(id);
  notice_.problem.clear();
  fallBack(id, std::string{messages::UiAddonKeptFailing},
           reasonText(FailingUiAddonKey, addon != nullptr ? addon->name : id));
  return true;
}

void UiAddonUse::usePlugins(bool on) {
  // Off and on again: a reload reads what changed.
  ui_->removeUiPlugins();
  pluginsOn_ = on;
  if (!on) {
    return;
  }
  for (const ui::UiAddon& plugin : catalog_.plugins) {
    if (auto added = ui_->addUiPlugin(plugin); !added) {
      core::logWarning(messages::UiPluginLeftOut, plugin.id, added.error().message);
      notice_.add(reasonText(BrokenUiPluginKey, plugin.name));
    }
  }
}

} // namespace dwe::app
