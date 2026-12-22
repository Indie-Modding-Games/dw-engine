#include "ItemKeeperPresenter.hpp"

#include <BagView.hpp>
#include <NameKeys.hpp>

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::app {
namespace {

using session::KeeperRow;
using session::KeeperSide;

constexpr std::string_view KeptList = "item_keeper.kept";
constexpr std::string_view BagList = "item_keeper.bag";

const char* keeperPhaseName(std::uint8_t phase) {
  constexpr std::array<const char*, 6> Names{"closed",  "ask",         "choice",
                                             "windows", "description", "farewell"};
  return phase < Names.size() ? Names.at(phase) : "?";
}

} // namespace

std::int32_t keeperRowCount(const session::ItemKeeper& keeper, KeeperSide side) {
  return side == KeeperSide::Kept ? static_cast<std::int32_t>(keeper.store().keptRows().size())
                                  : static_cast<std::int32_t>(keeper.store().bagRows().size());
}

std::optional<KeeperRow> keeperRowAt(const session::ItemKeeper& keeper, KeeperSide side,
                                     std::int32_t index) {
  if (index < 0) {
    return std::nullopt;
  }
  const auto at = static_cast<std::size_t>(index);
  if (side == KeeperSide::Kept) {
    const std::vector<KeeperRow> rows = keeper.store().keptRows();
    return at < rows.size() ? std::optional{rows[at]} : std::nullopt;
  }
  const std::vector<std::optional<KeeperRow>> rows = keeper.store().bagRows();
  return at < rows.size() ? rows[at] : std::nullopt;
}

screens::ScreenSettings itemKeeperSettings(const session::ItemKeeper& keeper,
                                           const assets::DigimonTable* species,
                                           const ItemKeeperVisit& visit) {
  const session::ItemKeeperLines& lines = keeper.rules().lines;
  const screens::NameKeys names{species, &keeper.items(), nullptr};
  std::string line;
  if (visit.phase == ItemKeeperPhase::Ask) {
    line = keeper.lineKey(lines.ask);
  } else if (visit.phase == ItemKeeperPhase::Farewell) {
    line = keeper.lineKey(lines.farewell);
  }
  const std::string& speaker = keeper.visit() ? keeper.visit()->keeperSpecies : std::string{};
  screens::ScreenSettings out{
      {.name = "item_keeper.phase",
       .value = std::string{keeperPhaseName(std::to_underlying(visit.phase))}},
      {.name = "item_keeper.speaker",
       .value = speaker.empty() ? std::string{} : names.species(speaker)},
      {.name = "item_keeper.line_key", .value = line},
      {.name = "item_keeper.choices_key", .value = keeper.lineKey(lines.choices)},
      {.name = "item_keeper.choice", .value = static_cast<double>(visit.choice)},
      {.name = "item_keeper.side", .value = visit.side == KeeperSide::Kept ? 0.0 : 1.0},
      {.name = "item_keeper.description_key",
       .value = visit.described ? names.itemDescription(*visit.described) : std::string{}},
      {.name = "item_keeper.description_species_key",
       .value = visit.described ? names.itemDescriptionSpecies(*visit.described) : std::string{}},
  };
  const auto addList = [&](std::string_view list, const KeeperListView& view,
                           const std::vector<std::optional<KeeperRow>>& rows) {
    out.push_back(
        {.name = std::string{list} + ".total", .value = static_cast<double>(rows.size())});
    out.push_back({.name = std::string{list} + ".top", .value = static_cast<double>(view.top)});
    out.push_back(
        {.name = std::string{list} + ".cursor", .value = static_cast<double>(view.cursor)});
    for (std::int32_t i = 0; i < KeeperVisibleRows; ++i) {
      const auto at = static_cast<std::size_t>(view.top + i);
      const std::optional<KeeperRow> row = at < rows.size() ? rows[at] : std::nullopt;
      const auto entry = static_cast<std::size_t>(i);
      out.push_back({.name = screens::listEntryName(list, entry, "name"),
                     .value = row ? names.item(row->item) : std::string{}});
      out.push_back({.name = screens::listEntryName(list, entry, "count"),
                     .value = static_cast<double>(row ? row->count : 0)});
      out.push_back(
          {.name = screens::listEntryName(list, entry, "movable"), .value = row && row->movable});
      const std::optional<screens::ItemIconView> icon =
          row ? screens::itemIconOf(keeper.items().at(row->item)) : std::nullopt;
      out.push_back({.name = screens::listEntryName(list, entry, "icon"),
                     .value = icon ? icon->image : std::string{}});
      out.push_back({.name = screens::listEntryName(list, entry, "icon_rect"),
                     .value = icon ? icon->rect : std::string{}});
    }
  };
  std::vector<std::optional<KeeperRow>> kept;
  for (const KeeperRow& row : keeper.store().keptRows()) {
    kept.emplace_back(row);
  }
  addList(KeptList, visit.kept, kept);
  addList(BagList, visit.bag, keeper.store().bagRows());
  return out;
}

} // namespace dwe::app
