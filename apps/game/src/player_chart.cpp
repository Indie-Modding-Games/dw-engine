#include "player_chart.hpp"

#include <CardTable.hpp>
#include <ChartLayout.hpp>
#include <CoreLog.hpp>
#include <DigimonTable.hpp>
#include <EvolutionTable.hpp>
#include <MedalTable.hpp>
#include <NameKeys.hpp>
#include <SpeciesCatalog.hpp>
#include <SpeciesExtra.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <format>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::app {
void publishChartDetailLayout(ui::UiFrame& ui, const assets::ChartDetailLayout& detail) {
  const auto publishMatrix = [&](std::string_view name, const auto& matrix) {
    for (std::size_t i = 0; i < matrix.size(); ++i)
      for (std::size_t j = 0; j < matrix[i].size(); ++j)
        ui.setSetting(std::format("player.chart.detail.{}.{}.{}", name, i, j),
                      static_cast<double>(matrix[i][j]));
  };
  publishMatrix("lines", detail.lines);
  publishMatrix("colors", detail.colors);
  publishMatrix("sprites", detail.sprites);
  publishMatrix("insets", detail.insets);
  ui.setSetting("player.chart.detail.layout_ready", true);
}

namespace {

// An installed species' name is a text key, in every language its folder has; the original's
// names stay as the chart has them.
std::string nameOf(std::string_view id, const assets::DigimonRow* row,
                   const assets::DigimonTable* species) {
  if (row == nullptr) {
    return std::string{id};
  }
  if (id.contains(':')) {
    return screens::NameKeys{species, nullptr, nullptr}.species(id);
  }
  return row->name;
}

std::size_t pathSlots(const assets::EvolutionTable& evolution) {
  std::size_t slots = 6;
  for (const auto& path : evolution.paths) {
    slots = std::max({slots, path.from.size(), path.to.size()});
  }
  return slots;
}

bool reachedBy(const assets::EvolutionTable& evolution, const ruleset::SpeciesExtra& extra,
               std::string_view id) {
  return std::ranges::contains(extra.specialTargets, id) ||
         std::ranges::any_of(evolution.paths, [&](const auto& path) {
           return std::ranges::contains(path.to, std::optional<std::string>{id});
         });
}

// The chart cell a path arrow points at: -1 for no arrow, -2 for a species off the chart.
template <typename Ref>
int chartTarget(const assets::EvolutionChart& chart, const Ref& ref) {
  if (!ref) {
    return -1;
  }
  int target = -2;
  for (std::size_t k = 0; k < chart.entries.size(); ++k) {
    target = chart.entries[k].digimon == *ref ? static_cast<int>(k) : target;
  }
  return target;
}

template <typename Refs>
void publishArrows(ui::UiFrame& ui, const assets::EvolutionChart& chart, std::size_t cell,
                   std::string_view direction, const Refs& refs) {
  for (std::size_t j = 0; j < refs.size(); ++j) {
    ui.setSetting(std::format("player.chart.{}.{}.{}", cell, direction, j),
                  static_cast<double>(chartTarget(chart, refs[j])));
  }
}

} // namespace

void publishPlayerChart(ui::UiFrame& ui, const assets::EvolutionChart& chart,
                        const assets::DigimonTable* species) {
  for (std::size_t i = 0; i < chart.entries.size(); ++i) {
    const auto& cell = chart.entries[i];
    const auto base = std::format("player.chart.{}.", i);
    for (const auto& [key, value] : {std::pair{"x", cell.x},
                                     {"y", cell.y},
                                     {"u", cell.u},
                                     {"v", cell.v},
                                     {"palette", cell.palette},
                                     {"index", cell.index}})
      ui.setSetting(base + key, static_cast<double>(value));
    ui.setSetting(base + "source", cell.image.empty()
                                       ? std::format("{}?palette={}", chart.image, cell.palette)
                                       : cell.image);
    const auto* row = species ? species->find(cell.digimon) : nullptr;
    ui.setSetting(base + "id", cell.digimon);
    ui.setSetting(base + "name", nameOf(cell.digimon, row, species));
    ui.setSetting(base + "level", static_cast<double>(row ? row->level : 0));
  }
  ui.setSetting("player.chart.count", static_cast<double>(chart.entries.size()));
}

void publishChartPaths(ui::Ui& ui, const assets::EvolutionChart& chart,
                       const assets::EvolutionTable& evolution) {
  const std::size_t slots = pathSlots(evolution);
  for (std::size_t i = 0; i < chart.entries.size(); ++i) {
    // A cell with no path row (a new species with none) has no arrows.
    for (std::size_t j = 0; j < slots; ++j) {
      ui.setSetting(std::format("player.chart.{}.from.{}", i, j), -1.0);
      ui.setSetting(std::format("player.chart.{}.to.{}", i, j), -1.0);
    }
    for (const auto& path : evolution.paths) {
      if (!path.digimon || *path.digimon != chart.entries[i].digimon) {
        continue;
      }
      publishArrows(ui, chart, i, "from", path.from);
      publishArrows(ui, chart, i, "to", path.to);
    }
  }
  ui.setSetting("player.chart.detail.paths_ready", true);
  core::logInfo("Chart detail: published {} evolution paths", evolution.paths.size());
}

void loadPlayerChartDetails(ui::Ui& ui, const assets::VirtualFileSystem& files,
                            const assets::EvolutionChart& chart) {
  const auto evolutionId = assets::AssetId::parse("data/evolution");
  if (auto evolution = assets::loadEvolutionTable(files, *evolutionId)) {
    publishChartPaths(ui, chart, *evolution);
  }
  const auto detailId = assets::AssetId::parse("data/evolution_chart_detail");
  if (files.resolve(*detailId) != nullptr) {
    auto detail = assets::loadChartDetailLayout(files, *detailId);
    if (detail)
      publishChartDetailLayout(ui, *detail);
    else
      core::logWarning("Chart detail metadata: {}", detail.error().message);
  }
}

assets::EvolutionChart chartWithExtraCells(const assets::EvolutionChart& chart,
                                           const ruleset::SpeciesExtra& extra,
                                           const assets::EvolutionTable& evolution,
                                           const assets::DigimonTable* species) {
  assets::EvolutionChart result = chart;
  for (const auto& [id, patch] : extra.species) {
    if (!patch.chart) {
      continue;
    }
    const bool onChart = std::ranges::any_of(
        result.entries, [&](const assets::ChartCell& cell) { return cell.digimon == id; });
    // Only a form some path or special leads to: a patch that adds none leaves the chart alone.
    const bool reached = reachedBy(evolution, extra, id);
    const auto icon =
        std::ranges::find(chart.entries, patch.chart->icon, &assets::ChartCell::digimon);
    if (onChart || !reached || icon == chart.entries.end()) {
      continue;
    }
    const auto* row = species != nullptr ? species->find(id) : nullptr;
    result.entries.push_back({.digimon = id,
                              .index = row != nullptr ? row->index : 0,
                              .x = patch.chart->x,
                              .y = patch.chart->y,
                              .u = icon->u,
                              .v = icon->v,
                              .palette = patch.chart->palette});
  }
  return result;
}

void publishRulesetChart(ui::Ui& ui, const assets::VirtualFileSystem& files,
                         const ruleset::Ruleset& rules) {
  const auto id = assets::AssetId::parse("data/evolution_chart");
  if (files.resolve(*id) == nullptr) {
    return;
  }
  auto chart = assets::loadEvolutionChart(files, *id);
  if (!chart) {
    core::logWarning("Chart metadata: {}", chart.error().message);
    return;
  }
  auto evolution = ruleset::loadPatchedEvolutionTable(files, rules);
  if (!evolution) {
    core::logWarning("Chart paths: {}", evolution.error().message);
    return;
  }
  auto extra = ruleset::readSpeciesExtra(rules);
  if (!extra) {
    core::logWarning("Chart cells: {}", extra.error().message);
    extra = ruleset::SpeciesExtra{};
  }
  auto species = ruleset::loadPatchedDigimonTable(files, rules);
  const assets::DigimonTable* table = species ? &*species : nullptr;
  auto catalog = dwe::species::SpeciesCatalog::read(files);
  const assets::EvolutionChart cells = dwe::species::layoutChart(
      chartWithExtraCells(*chart, *extra, *evolution, table),
      {.catalog = catalog ? &*catalog : nullptr,
       .species = table,
       .reached = [&](std::string_view id) { return reachedBy(*evolution, *extra, id); },
       .hasAsset =
           [&](std::string_view asset) {
             const auto id = assets::AssetId::parse(asset);
             return id && files.resolve(*id) != nullptr;
           }});
  publishPlayerChart(ui, cells, table);
  publishChartPaths(ui, cells, *evolution);
  // The Megas, the Mega step's (its mega list) and the species of level 6: the chart draws them in
  // a Mega box of their own.
  std::string megas;
  const auto addMega = [&](std::string_view mega) {
    megas += std::format("{}{}", megas.empty() ? "" : ",", mega);
  };
  if (extra->megaStep) {
    std::ranges::for_each(extra->megaStep->mega, addMega);
  }
  for (const assets::ChartCell& cell : cells.entries) {
    const auto* row = table != nullptr ? table->find(cell.digimon) : nullptr;
    if (row != nullptr && row->level == assets::MegaLevel) {
      addMega(cell.digimon);
    }
  }
  ui.setSetting("player.chart.mega", megas);
  core::logInfo("Chart: {} cells for ruleset {}", cells.entries.size(), rules.id());
}

void loadPlayerChart(ui::Ui& ui, const assets::VirtualFileSystem& files) {
  const auto id = assets::AssetId::parse("data/evolution_chart");
  if (files.resolve(*id) == nullptr)
    return;
  auto chart = assets::loadEvolutionChart(files, *id);
  if (!chart) {
    core::logWarning("Chart metadata: {}", chart.error().message);
    return;
  }
  const auto speciesId = assets::AssetId::parse("data/digimon");
  auto species = assets::loadDigimonTable(files, *speciesId);
  publishPlayerChart(ui, *chart, species ? &*species : nullptr);
  ui.setSetting("player.chart.mega", std::string{});
  loadPlayerChartDetails(ui, files, *chart);
}

void loadPlayerMedalsAndCards(ui::UiFrame& ui, const assets::VirtualFileSystem& files) {
  if (auto medals = assets::loadMedalTable(files); !medals) {
    core::logWarning("Medals: {}", medals.error().message);
  } else if (*medals) {
    for (const auto& medal : (*medals)->medals) {
      const auto base = std::format("player.medal.{}.", medal.index);
      ui.setSetting(base + "name", medal.name);
      for (std::size_t line = 0; line < medal.description.size(); ++line)
        ui.setSetting(std::format("{}line.{}", base, line), medal.description[line]);
    }
  }
  if (auto cards = assets::loadCardTable(files); !cards) {
    core::logWarning("Cards: {}", cards.error().message);
  } else if (*cards) {
    for (const auto& card : (*cards)->cards) {
      ui.setSetting(std::format("player.card.{}.palette", card.index),
                    static_cast<double>(card.iconPalette.value_or(0)));
      ui.setSetting(std::format("player.card.{}.icon", card.index),
                    card.icon.empty() ? std::string{} : "/" + card.icon);
    }
  }
}
} // namespace dwe::app
