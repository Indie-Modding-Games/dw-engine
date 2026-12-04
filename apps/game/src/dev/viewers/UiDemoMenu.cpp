#include "UiDemoMenu.hpp"

#include <OptionId.hpp>
#include <dwe/core/log.hpp>
#include <dwe/screens/bag_view.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <variant>

#include "minimap_setting.hpp"

namespace dwe::app {

namespace {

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

// The bag slot or sort order a command names: a whole number below `count`.
std::optional<std::size_t> indexBelow(const ui::UiValue& value, std::size_t count) {
  const auto* number = std::get_if<double>(&value);
  if (number == nullptr || *number < 0 || *number >= static_cast<double>(count)) {
    return std::nullopt;
  }
  return static_cast<std::size_t>(*number);
}

core::Result<void> sortInBag(DemoBag& bag, const ui::UiValue& value) {
  const auto order = indexBelow(value, bag.inventory.rules().sortOrders.size());
  if (!order) {
    return core::fail("Invalid preview bag command");
  }
  return bag.inventory.sort(*order, bag.items);
}

core::Result<void> dropFromBag(DemoBag& bag, const ui::UiValue& value) {
  const auto slot = indexBelow(value, bag.inventory.slots().size());
  if (!slot) {
    return core::fail("Invalid preview bag command");
  }
  return bag.inventory.discard(*slot, bag.items, game::inventory::UseContext::Field);
}

void setFullscreen(ui::Ui& ui, platform::Window& window, DemoDisplaySettings& settings,
                   bool fullscreen) {
  if (auto changed = window.setFullscreen(fullscreen); changed) {
    settings.fullscreen = fullscreen;
  } else {
    core::logWarning("ui demo: {}", changed.error().message);
  }
  ui.setSetting(contract::optionName(contract::OptionId::Fullscreen), settings.fullscreen);
}

} // namespace

void DemoBag::publish(ui::Ui& ui) const {
  const screens::NameKeys names{nullptr, &items, nullptr};
  screens::publish(ui,
                   screens::settingsOf(screens::bagViewOf(inventory, items, names,
                                                          game::inventory::UseContext::Field)),
                   screens::BagRevisionSetting);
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

void DemoMenuRoutes::useBag() {
  core::logInfo("ui demo: Use requires a game session; preview bag unchanged");
}

void DemoMenuRoutes::moveBag(const ui::UiValue& value) {
  report(contract::CommandId::BagMove, moveInBag(bag_->inventory, value));
}

void DemoMenuRoutes::sortBag(const ui::UiValue& value) {
  report(contract::CommandId::BagSort, sortInBag(*bag_, value));
}

void DemoMenuRoutes::dropBag(const ui::UiValue& value) {
  report(contract::CommandId::BagDrop, dropFromBag(*bag_, value));
}

void DemoMenuRoutes::report(contract::CommandId command, const core::Result<void>& changed) {
  const std::string_view name = contract::commandName(command);
  if (!changed) {
    core::logWarning("ui demo: {} failed: {}", name, changed.error().message);
    return;
  }
  bag_->publish(ui_);
  const auto occupied = std::ranges::count_if(bag_->inventory.slots(),
                                              [](const auto& slot) { return slot.has_value(); });
  core::logInfo("ui demo: applied {}; {} occupied preview slots", name, occupied);
}

void DemoMenuRoutes::toggleTechnique(const ui::UiValue& value) {
  const auto* slot = std::get_if<double>(&value);
  if (techniques_ == nullptr || slot == nullptr || *slot < 0 || *slot >= 16 ||
      *slot != static_cast<double>(static_cast<int>(*slot))) {
    return;
  }
  techniques_->toggle(ui_, static_cast<session::MoveSlot>(*slot));
}

void DemoMenuRoutes::openPartnerMenu(const ui::UiValue& value) {
  const auto* page = std::get_if<std::string>(&value);
  const bool items = page != nullptr && *page == "items";
  ui_.setSetting("partner_menu.start_page", std::string{items ? "items" : "status"});
  ui_.hide("pause_menu");
  ui_.show("partner_menu", true);
}

void applyDemoOption(const ui::UiCommand& command, ui::Ui& ui, platform::Window& window,
                     DemoDisplaySettings& settings) {
  using contract::OptionId;
  const std::optional<OptionId> option = contract::optionIdOf(command.name);
  if (option == OptionId::Minimap || option == OptionId::MinimapVisible) {
    ui.setSetting(MinimapSetting, std::string{minimapModeOf(command.value)});
  } else if (option == OptionId::MinimapSize &&
             std::holds_alternative<std::string>(command.value)) {
    ui.setSetting(command.name, command.value);
  } else if (option == OptionId::Fullscreen && std::holds_alternative<bool>(command.value)) {
    setFullscreen(ui, window, settings, std::get<bool>(command.value));
  } else if (option == OptionId::UiScale && std::holds_alternative<double>(command.value)) {
    ui.setScale(static_cast<float>(std::get<double>(command.value)));
    settings.uiScale = ui.scale();
    ui.setSetting(command.name, settings.uiScale);
  } else if (option == OptionId::Vsync) {
    // The device picks its present mode when it is created; the menu keeps showing the real one.
    core::logInfo("ui demo: vsync cannot change while running yet");
    ui.setSetting(command.name, true);
  }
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
