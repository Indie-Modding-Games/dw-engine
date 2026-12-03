#include "UiDemoMenu.hpp"

#include <dwe/core/log.hpp>
#include <dwe/screens/bag_view.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <sstream>
#include <string>
#include <string_view>
#include <variant>

#include "minimap_setting.hpp"

namespace dwe::app {

namespace {

std::string describe(const ui::UiValue& value) {
  if (const auto* flag = std::get_if<bool>(&value)) {
    return *flag ? "true" : "false";
  }
  if (const auto* number = std::get_if<double>(&value)) {
    return std::to_string(*number);
  }
  if (const auto* text = std::get_if<std::string>(&value)) {
    return *text;
  }
  return "-";
}

core::Result<void> moveInBag(game::inventory::Inventory& inventory, const ui::UiValue& value) {
  const auto* text = std::get_if<std::string>(&value);
  if (text == nullptr) {
    return core::fail("Invalid preview bag command");
  }
  std::istringstream words{*text};
  int from = -1;
  int to = -1;
  if (!(words >> from >> to) || from < 0 || to < 0) {
    return core::fail("Invalid preview bag command");
  }
  return inventory.move(static_cast<std::size_t>(from), static_cast<std::size_t>(to));
}

core::Result<void> sortOrDrop(DemoBag& bag, const ui::UiCommand& command) {
  const auto* number = std::get_if<double>(&command.value);
  if (number == nullptr || *number < 0) {
    return core::fail("Invalid preview bag command");
  }
  if (command.name == "bag_sort" &&
      *number < static_cast<double>(bag.inventory.rules().sortOrders.size())) {
    return bag.inventory.sort(static_cast<std::size_t>(*number), bag.items);
  }
  if (command.name == "bag_drop" && *number < static_cast<double>(bag.inventory.slots().size())) {
    return bag.inventory.discard(static_cast<std::size_t>(*number), bag.items,
                                 game::inventory::UseContext::Field);
  }
  return core::fail("Invalid preview bag command");
}

void toggleTechnique(DemoTechniques* techniques, ui::Ui& ui, const ui::UiValue& value) {
  const auto* slot = std::get_if<double>(&value);
  if (techniques == nullptr || slot == nullptr || *slot < 0 || *slot >= 16 ||
      *slot != static_cast<double>(static_cast<int>(*slot))) {
    return;
  }
  techniques->toggle(ui, static_cast<session::MoveSlot>(*slot));
}

void setFullscreen(ui::Ui& ui, platform::Window& window, DemoDisplaySettings& settings,
                   bool fullscreen) {
  if (auto changed = window.setFullscreen(fullscreen); changed) {
    settings.fullscreen = fullscreen;
  } else {
    core::logWarning("ui demo: {}", changed.error().message);
  }
  ui.setSetting("fullscreen", settings.fullscreen);
}

void openPartnerMenu(ui::Ui& ui, const ui::UiValue& value) {
  const auto* page = std::get_if<std::string>(&value);
  const bool items = page != nullptr && *page == "items";
  ui.setSetting("partner_menu.start_page", std::string{items ? "items" : "status"});
  ui.hide("pause_menu");
  ui.show("partner_menu", true);
}

void applyOption(const ui::UiCommand& command, ui::Ui& ui, platform::Window& window,
                 DemoDisplaySettings& settings) {
  if (command.name == MinimapSetting || command.name == LegacyMinimapVisibleSetting) {
    ui.setSetting(MinimapSetting, std::string{minimapModeOf(command.value)});
  } else if (command.name == "minimap_size" && std::holds_alternative<std::string>(command.value)) {
    ui.setSetting("minimap_size", command.value);
  } else if (command.name == "fullscreen" && std::holds_alternative<bool>(command.value)) {
    setFullscreen(ui, window, settings, std::get<bool>(command.value));
  } else if (command.name == "ui_scale" && std::holds_alternative<double>(command.value)) {
    ui.setScale(static_cast<float>(std::get<double>(command.value)));
    settings.uiScale = ui.scale();
    ui.setSetting("ui_scale", settings.uiScale);
  } else if (command.name == "vsync") {
    // The device picks its present mode when it is created; the menu keeps showing the real one.
    core::logInfo("ui demo: vsync cannot change while running yet");
    ui.setSetting("vsync", true);
  } else if (command.name == "open_partner_menu") {
    openPartnerMenu(ui, command.value);
  }
}

} // namespace

void DemoBag::publish(ui::Ui& ui) const {
  const screens::NameKeys names{nullptr, &items, nullptr};
  screens::publish(ui,
                   screens::settingsOf(screens::bagViewOf(inventory, items, names,
                                                          game::inventory::UseContext::Field)),
                   screens::BagRevisionSetting);
}

bool DemoBag::handle(const ui::UiCommand& command, ui::Ui& ui) {
  if (command.name == "bag_use") {
    core::logInfo("ui demo: Use requires a game session; preview bag unchanged");
    return true;
  }
  if (command.name != "bag_move" && command.name != "bag_sort" && command.name != "bag_drop") {
    return false;
  }
  const core::Result<void> changed =
      command.name == "bag_move" ? moveInBag(inventory, command.value) : sortOrDrop(*this, command);
  if (!changed) {
    core::logWarning("ui demo: {} failed: {}", command.name, changed.error().message);
    return true;
  }
  publish(ui);
  const auto occupied =
      std::ranges::count_if(inventory.slots(), [](const auto& slot) { return slot.has_value(); });
  core::logInfo("ui demo: applied {}; {} occupied preview slots", command.name, occupied);
  return true;
}

void DemoTechniques::publish(ui::Ui& ui) {
  game::battle::Combatant partner;
  for (std::size_t i = 0; i < moves.equipped.size(); ++i) {
    if (moves.equipped[i]) {
      partner.moves[i] = species.moves[static_cast<std::size_t>(*moves.equipped[i])];
    }
  }
  const screens::NameKeys names{nullptr, nullptr, &catalog};
  status.techniques = screens::equippedTechniqueViewsOf(partner, catalog, names);
  status.techniqueChoices = {};
  screens::setTechniqueChoices(status, species, moves, catalog, partner.moveVariants, names);
  screens::publish(ui, screens::settingsOf(status), screens::PartnerRevisionSetting);
}

void DemoTechniques::toggle(ui::Ui& ui, session::MoveSlot slot) {
  const auto result = session::toggleTechnique(moves, species, catalog, slot);
  core::logInfo("ui demo: technique slot {} outcome {}", slot, static_cast<int>(result));
  ui.setSetting("partner.technique.result",
                std::string{result == session::TechniqueToggle::Full ? "partner_menu.tech.full"
                            : result == session::TechniqueToggle::Unavailable
                                ? "partner_menu.tech.unavailable"
                                : ""});
  publish(ui);
}

bool applyDemoCommand(const ui::UiCommand& command, ui::Ui& ui, platform::Window& window,
                      DemoDisplaySettings& settings, DemoBag* bag, DemoTechniques* techniques) {
  core::logInfo("ui demo: command {} = {}", command.name, describe(command.value));
  if (bag != nullptr && bag->handle(command, ui)) {
    return true;
  }
  if (command.name == "partner_toggle_technique") {
    toggleTechnique(techniques, ui, command.value);
    return true;
  }
  if (command.name == "quit") {
    return false;
  }
  applyOption(command, ui, window, settings);
  return true;
}

void logMenuLayout(const ui::Ui& ui) {
  constexpr std::array Entries{"continue",     "open-minimap", "open-options",  "quit",
                               "minimap-mode", "minimap-size", "minimap-back",  "tab-game",
                               "tab-graphics", "tab-sound",    "tab-interface", "display-mode",
                               "ui-scale",     "vsync",        "options-reset", "options-back"};
  std::string line;
  for (const std::string_view entry : Entries) {
    const auto center = ui.elementCenter("pause_menu", entry);
    if (center && (center->x > 0.0F || center->y > 0.0F)) {
      line += std::format(" {}@{:.0f},{:.0f}", entry, center->x, center->y);
    }
  }
  core::logInfo("ui demo: page {}:{}", ui.elementText("pause_menu", "title"), line);
}

void UiCost::add(double seconds, std::size_t draws) {
  total_ += seconds;
  worst_ = std::max(worst_, seconds);
  draws_ = draws;
  if (++frames_ == ReportFrames) {
    constexpr double Milliseconds = 1000.0;
    core::logInfo("ui demo: ui cost {:.3f} ms per frame on average, {:.3f} ms at worst, {} draws",
                  total_ / static_cast<double>(frames_) * Milliseconds, worst_ * Milliseconds,
                  draws_);
    *this = UiCost{};
  }
}

} // namespace dwe::app
