#include "dev_menu_screen.hpp"

#include <dwe/core/log.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <map>
#include <ranges>
#include <utility>

namespace dwe::app {
namespace {

constexpr std::string_view CloseCommand = "dev_menu_close";

void addList(screens::ScreenSettings& out, std::string_view list,
             const std::vector<DevMenuEntry>& entries) {
  out.push_back({.name = std::format("dev_menu.{}.count", list),
                 .value = static_cast<double>(entries.size())});
  for (std::size_t i = 0; i < entries.size(); ++i) {
    out.push_back({.name = std::format("dev_menu.{}.{}.id", list, i), .value = entries[i].id});
    out.push_back(
        {.name = std::format("dev_menu.{}.{}.name", list, i), .value = entries[i].nameKey});
    out.push_back(
        {.name = std::format("dev_menu.{}.{}.form", list, i), .value = entries[i].formKey});
    out.push_back({.name = std::format("dev_menu.{}.{}.number", list, i),
                   .value = static_cast<double>(entries[i].formNumber)});
  }
}

} // namespace

std::vector<DevMenuEntry>
devMenuSpecies(std::span<const std::string> targets, const assets::DigimonTable& table,
               const std::function<std::string(std::string_view)>& nameKey,
               const std::function<bool(std::string_view)>& walksOnItsOwn) {
  std::vector<DevMenuEntry> entries;
  std::map<std::string_view, std::vector<std::pair<const assets::DigimonRow*, std::size_t>>> named;
  for (const std::string& target : targets) {
    if (const assets::DigimonRow* row = table.find(target)) {
      named[row->name].emplace_back(row, entries.size());
    }
    entries.push_back({
        .id = target,
        .nameKey = nameKey(target),
    });
  }
  for (auto& [name, copies] : named) {
    std::ranges::sort(copies, {}, [](const auto& copy) { return copy.first->index; });
    std::vector<std::size_t> maps;
    std::vector<std::size_t> scenes;
    for (const auto& [row, entry] : copies | std::views::drop(1)) {
      (walksOnItsOwn(row->id) ? maps : scenes).push_back(entry);
    }
    const auto mark = [&](const std::vector<std::size_t>& kind, std::string_view key,
                          std::string_view numberKey) {
      for (std::size_t i = 0; i < kind.size(); ++i) {
        DevMenuEntry& entry = entries.at(kind[i]);
        entry.formKey = std::string{kind.size() > 1 ? numberKey : key};
        entry.formNumber = kind.size() > 1 ? static_cast<int>(i) + 1 : 0;
      }
    };
    mark(maps, MapCopyKey, MapCopyNumberKey);
    mark(scenes, SceneCopyKey, SceneCopyNumberKey);
  }
  return entries;
}

screens::ScreenSettings devMenuSettings(const DevMenuLists& lists) {
  screens::ScreenSettings out;
  addList(out, "items", lists.items);
  addList(out, "species", lists.species);
  addList(out, "maps", lists.maps);
  out.push_back({.name = "dev_menu.game", .value = lists.game});
  return out;
}

bool DevMenuScreen::isOpen() const {
  return ui_->isVisible(DevMenuDocument);
}

void DevMenuScreen::open(const DevMenuLists& lists) {
  for (const auto& setting : devMenuSettings(lists)) {
    ui_->setSetting(setting.name, setting.value);
  }
  core::logInfo("game: developer menu open ({} items, {} species, {} maps)", lists.items.size(),
                lists.species.size(), lists.maps.size());
  ui_->show(DevMenuDocument, true);
}

void DevMenuScreen::close() {
  ui_->hide(DevMenuDocument);
}

bool DevMenuScreen::handle(const ui::UiCommand& command) {
  if (command.name != CloseCommand) {
    return false;
  }
  close();
  return true;
}

} // namespace dwe::app
