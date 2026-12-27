#include "DevMenuScreen.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <map>
#include <ranges>
#include <utility>

namespace dwe::app {
namespace {

constexpr std::string_view RevisionSetting = "dev_menu.revision";
constexpr std::string_view AnswerSetting = "dev_menu.answer";
constexpr std::string_view FilterSetting = "dev_menu.filter";
constexpr std::string_view FilteringSetting = "dev_menu.filtering";
constexpr std::size_t LongestFilter = 40;

void eraseLetter(std::string& text) {
  const auto goesOn = [](char byte) { return (static_cast<unsigned char>(byte) & 0xC0U) == 0x80U; };
  while (!text.empty() && goesOn(text.back())) {
    text.pop_back();
  }
  if (!text.empty()) {
    text.pop_back();
  }
}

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
    out.push_back(
        {.name = std::format("dev_menu.{}.{}.picture", list, i), .value = entries[i].picture});
    out.push_back({.name = std::format("dev_menu.{}.{}.picture_rect", list, i),
                   .value = entries[i].pictureRect});
    out.push_back({.name = std::format("dev_menu.{}.{}.group", list, i),
                   .value = static_cast<double>(entries[i].group)});
  }
}

} // namespace

std::vector<DevMenuEntry>
devMenuSpecies(std::span<const std::string> targets, const assets::DigimonTable& table,
               const SpeciesNameKey& nameKey,
               const std::function<bool(std::string_view)>& walksOnItsOwn) {
  std::vector<DevMenuEntry> entries;
  std::map<std::string_view, std::vector<std::pair<const assets::DigimonRow*, std::size_t>>> named;
  for (const std::string& target : targets) {
    const assets::DigimonRow* row = table.find(target);
    if (row != nullptr) {
      named[row->name].emplace_back(row, entries.size());
    }
    entries.push_back(
        {.id = target, .nameKey = nameKey(target), .group = row != nullptr ? row->level : 0});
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
  filter_.clear();
  filtering_ = false;
  publishFilter();
  ui_->show(DevMenuDocument, true);
}

void DevMenuScreen::close() {
  filtering_ = false;
  ui_->hide(DevMenuDocument);
}

void DevMenuScreen::show(const DevMenuFacts& facts) {
  screens::publish(*ui_, devMenuFactSettings(facts), RevisionSetting);
}

void DevMenuScreen::answer() {
  screens::countUp(*ui_, AnswerSetting);
}

void DevMenuScreen::type(std::string_view text, bool enter) {
  if (filter_.size() + text.size() <= LongestFilter) {
    filter_ += text;
  }
  filtering_ = filtering_ && !enter;
  publishFilter();
}

void DevMenuScreen::filter(const ui::UiValue& what) {
  const std::string* word = std::get_if<std::string>(&what);
  if (word == nullptr) {
    return;
  }
  if (*word == "open") {
    filtering_ = true;
  } else if (*word == "close") {
    filtering_ = false;
  } else if (*word == "clear") {
    filter_.clear();
  } else if (*word == "erase") {
    filtering_ = filtering_ && !filter_.empty();
    eraseLetter(filter_);
  }
  publishFilter();
}

void DevMenuScreen::publishFilter() {
  ui_->setSetting(FilterSetting, filter_);
  ui_->setSetting(FilteringSetting, filtering_);
}

} // namespace dwe::app
