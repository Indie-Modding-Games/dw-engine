#include "UiDemoFixtures.hpp"

#include <CoreLog.hpp>
#include <DigimonTable.hpp>
#include <EvolutionChart.hpp>
#include <InventoryBagMenu.hpp>
#include <ItemTable.hpp>
#include <MoveTable.hpp>
#include <RaiseTable.hpp>
#include <Ruleset.hpp>

#include <cstddef>
#include <format>
#include <fstream>
#include <string>
#include <utility>

#include "minimap_setting.hpp"
#include "player_chart.hpp"

namespace dwe::app {

namespace {

constexpr std::streamoff LargestMetadata = 65536;

struct MetadataFile {
  std::string text;
  bool read = false;
};

// A metadata file of at most 64 KiB; none when it is empty or larger.
std::optional<MetadataFile> readMetadata(const std::filesystem::path& path) {
  std::ifstream file{path, std::ios::binary | std::ios::ate};
  const auto bytes = file.tellg();
  if (bytes <= 0 || bytes > LargestMetadata) {
    return std::nullopt;
  }
  std::string text(static_cast<std::size_t>(bytes), '\0');
  file.seekg(0);
  file.read(text.data(), static_cast<std::streamsize>(text.size()));
  return MetadataFile{.text = std::move(text), .read = static_cast<bool>(file)};
}

std::string raisedCells(const assets::EvolutionChart& chart, bool allRaised) {
  std::string raised;
  for (const auto& cell : chart.entries) {
    if (!allRaised && &cell != &chart.entries.front()) {
      continue;
    }
    if (!raised.empty()) {
      raised += ',';
    }
    raised += std::to_string(cell.index);
  }
  return raised;
}

int fillBag(game::inventory::Inventory& bag, const assets::ItemTable& items, int slots) {
  int filled = 0;
  for (const auto& entry : items.entries()) {
    if (entry.droppable != 1 || !entry.iconPalette) {
      continue;
    }
    if (bag.add(items.handleOf(entry), filled % 4 + 1).added > 0) {
      ++filled;
    }
    if (filled >= slots - 1) {
      break;
    }
  }
  return filled;
}

// Includes one read-only item to exercise unavailable Use/Drop without altering game data.
void addRestrictedSample(game::inventory::Inventory& bag, const assets::ItemTable& items) {
  for (const auto& entry : items.entries()) {
    if (entry.itemColor != 255 || !entry.iconPalette ||
        entry.droppable == bag.rules().use.discardDroppable) {
      continue;
    }
    const auto added = bag.add(items.handleOf(entry), 1);
    core::logInfo("ui demo: restricted sample {} (color {}, droppable {}, added {})", entry.id,
                  entry.itemColor, entry.droppable, added.added);
    return;
  }
}

std::optional<session::PartnerMoves> demoMoves(const assets::DigimonRow& species,
                                               const game::battle::MoveCatalog& catalog) {
  session::PartnerMoves moves;
  for (std::size_t slot = 0; slot < species.moves.size(); ++slot) {
    const auto ref = species.moves[slot] ? catalog.find(*species.moves[slot]) : std::nullopt;
    if (!ref) {
      continue;
    }
    if (catalog.at(*ref).finisher) {
      moves.equipped[game::battle::FinisherSlot] = static_cast<session::MoveSlot>(slot);
    } else if (moves.learned.size() < 4) {
      session::learn(moves, *species.moves[slot]);
      if (!moves.equipped[0] && catalog.at(*ref).power > 0) {
        moves.equipped[0] = static_cast<session::MoveSlot>(slot);
      }
    }
  }
  if (moves.learned.size() < 4 || !moves.equipped[0]) {
    return std::nullopt;
  }
  return moves;
}

std::optional<game::battle::MoveCatalog> demoCatalog(const assets::VirtualFileSystem& files) {
  auto table = assets::loadMoveTable(files, *assets::AssetId::parse("data/moves"));
  auto rules = ruleset::loadRuleset(files, "original");
  if (!table || !rules) {
    return std::nullopt;
  }
  auto battleRules = game::battle::readBattleRules(*rules);
  if (!battleRules) {
    return std::nullopt;
  }
  auto catalog = game::battle::MoveCatalog::build(*table, *battleRules);
  if (!catalog) {
    return std::nullopt;
  }
  return std::move(*catalog);
}

} // namespace

void setPlayerFixture(ui::UiFrame& ui) {
  ui.setSetting("player.name", std::string{"CODEX"});
  ui.setSetting("player.level", 0.0);
  ui.setSetting("player.bits", 0.0);
  ui.setSetting("player.seconds", 27720.0);
  ui.setSetting("player.raised", 1.0);
  ui.setSetting("player.medals", 0.0);
}

void setMenuFixture(ui::UiFrame& ui, const DemoDisplaySettings& settings, bool fishing) {
  ui.setSetting(MinimapSetting, std::string{MinimapOn});
  ui.setSetting("minimap_size", std::string{"medium"});
  ui.setSetting("fullscreen", settings.fullscreen);
  ui.setSetting("ui_scale", settings.uiScale);
  ui.setSetting("vsync", true);
  ui.setSetting("touch.available", true);
  ui.setSetting("touch_scale", 100.0);
  ui.setSetting("touch_opacity", 100.0);
  ui.setSetting("refresh_rate.available", true);
  ui.setSetting("refresh_rate", 0.0);
  // Representative menu values; the demo has no running game session.
  ui.setSetting("hud.clock.year", 1.0);
  ui.setSetting("hud.clock.day", 1.0);
  ui.setSetting("pause_menu.fishing", fishing ? 2.0 : 0.0);
}

screens::PartnerStatusView partnerStatusFixture() {
  screens::PartnerStatusView status;
  status.nameKey = "partner_menu.species";
  status.nickname = "CODEX";
  status.ageDays = 3;
  status.conditionKeys = {"partner_menu.condition.hungry"};
  status.weight = 17;
  status.lives = 3;
  status.hp = 1234;
  status.maxHp = 4321;
  status.mp = 234;
  status.maxMp = 678;
  status.pools = {
      {{"main.stat_labels.0000", 4321, 0, 9999}, {"main.stat_labels.0001", 678, 0, 9999}}};
  status.stats = {{{"main.stat_labels.0002", 123, 0, 999},
                   {"main.stat_labels.0003", 234, 0, 999},
                   {"main.stat_labels.0004", 345, 0, 999},
                   {"main.stat_labels.0005", 456, 0, 999}}};
  status.meters = {{"partner_menu.happiness", 75, -100, 100, true},
                   {"partner_menu.discipline", 25, 0, 100, true},
                   {"partner_menu.virus", 10, 0, 100, false}};
  status.tiredness = {"partner_menu.tiredness", 40, 0, 100, false};
  status.careMistakes = 2;
  status.techniques[0] = screens::TechniqueView{
      .nameKey = "dev.technique", .power = 123, .mpCost = 45, .range = 2, .effect = 1};
  status.techniques[2] = screens::TechniqueView{
      .nameKey = "dev.technique", .power = 0, .mpCost = 12, .range = 4, .effect = 0};
  status.techniques[3] = screens::TechniqueView{
      .nameKey = "dev.finisher", .power = 234, .mpCost = 0, .range = 3, .effect = 3};
  return status;
}

void publishEmptyBag(ui::UiFrame& ui) {
  ui.setSetting("bag.slot.count", 10.0);
  ui.setSetting("bag.money", 0.0);
  for (int slot = 0; slot < 10; ++slot) {
    ui.setSetting(std::format("bag.slot.{}.empty", slot), true);
  }
  ui.setSetting("bag.revision", 1.0);
}

bool loadChartFixture(ui::Ui& ui, const assets::VirtualFileSystem& files,
                      const std::filesystem::path& path, bool allRaised) {
  const std::optional<MetadataFile> file = readMetadata(path);
  if (!file) {
    core::logError("ui demo: invalid chart metadata file");
    return false;
  }
  auto chart = assets::parseEvolutionChart(file->text);
  if (!file->read || !chart) {
    core::logError("ui demo: cannot read chart metadata");
    return false;
  }
  auto species = assets::loadDigimonTable(files, *assets::AssetId::parse("data/digimon"));
  publishPlayerChart(ui, *chart, species ? &*species : nullptr);
  loadPlayerChartDetails(ui, files, *chart);
  ui.setSetting("player.chart.raised", raisedCells(*chart, allRaised));
  ui.setSetting("player.chart.preview", true);
  core::logInfo("ui demo: Chart has {} cells; all-raised fixture={}", chart->entries.size(),
                allRaised);
  return true;
}

bool loadChartDetailFixture(ui::Ui& ui, const std::filesystem::path& path) {
  const std::optional<MetadataFile> file = readMetadata(path);
  if (!file) {
    core::logError("ui demo: invalid chart detail metadata file");
    return false;
  }
  auto detail = assets::parseChartDetailLayout(file->text);
  if (!file->read || !detail) {
    core::logError("ui demo: cannot read chart detail metadata");
    return false;
  }
  publishChartDetailLayout(ui, *detail);
  core::logInfo("ui demo: Chart detail layout loaded");
  return true;
}

core::Result<DemoBag> makeDemoBag(const assets::VirtualFileSystem& files, int slots) {
  auto items = assets::loadItemTable(files);
  auto rules = ruleset::loadRuleset(files, "original");
  if (!items || !rules) {
    return std::unexpected{!items ? items.error() : rules.error()};
  }
  auto bag = game::inventory::inventoryFromRuleset(*rules);
  if (!bag) {
    return std::unexpected{bag.error()};
  }
  if (auto resized = bag->setSlotCount(slots); !resized) {
    return std::unexpected{resized.error()};
  }
  const int filled = fillBag(*bag, *items, slots);
  if (filled >= 2) {
    if (auto moved = game::inventory::moveSlot(*bag, static_cast<std::size_t>(filled - 1),
                                               static_cast<std::size_t>(slots - 1));
        !moved) {
      return std::unexpected{moved.error()};
    }
  }
  addRestrictedSample(*bag, *items);
  return DemoBag{.items = std::move(*items), .inventory = std::move(*bag)};
}

std::optional<DemoTechniques> makeDemoTechniques(const assets::VirtualFileSystem& files,
                                                 const screens::PartnerStatusView& status,
                                                 PartnerPortrait& portrait, ui::Ui& ui) {
  auto raiseTable = assets::loadRaiseTable(files, *assets::AssetId::parse("data/raise"));
  auto speciesTable = assets::loadDigimonTable(files, *assets::AssetId::parse("data/digimon"));
  std::optional<game::battle::MoveCatalog> catalog = demoCatalog(files);
  if (!speciesTable || !catalog) {
    return std::nullopt;
  }
  for (const auto& species : speciesTable->digimon) {
    std::optional<session::PartnerMoves> moves = demoMoves(species, *catalog);
    if (!moves) {
      continue;
    }
    core::logInfo("ui demo: isolated technique editor species {}, four learned, one equipped",
                  species.id);
    DemoTechniques techniques{species, std::move(*catalog), std::move(*moves), status};
    const auto* raise = raiseTable ? raiseTable->find(species.id) : nullptr;
    techniques.status.nameKey = species.name;
    if (raise != nullptr) {
      if (auto loaded = portrait.load(files, species.id, *raise); !loaded) {
        core::logWarning("ui demo portrait: {}", loaded.error().message);
      }
    }
    screens::setProfileSpecies(techniques.status, species, raise ? raise->sleepCycle : -1);
    core::logInfo("ui demo: profile type {}, active {}", species.type,
                  techniques.status.activePattern);
    techniques.publish(ui);
    return techniques;
  }
  return std::nullopt;
}

} // namespace dwe::app
