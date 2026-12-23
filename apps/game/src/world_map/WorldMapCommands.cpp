#include "world_map/WorldMapCommands.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <variant>

#include "world_map/WorldMapStage.hpp"

namespace dwe::app {

using game::world_chart::Level;

namespace {

// A row of a list, from the document's number.
std::optional<std::size_t> rowOf(const ui::UiValue& value) {
  constexpr double Most = 1000.0;
  const auto* number = std::get_if<double>(&value);
  return number != nullptr && *number >= 0.0 && *number < Most
             ? std::optional{static_cast<std::size_t>(*number)}
             : std::nullopt;
}

} // namespace

void WorldMapCommands::use(const ui::UiValue& tool) {
  const auto* name = std::get_if<std::string>(&tool);
  if (const auto known = name != nullptr ? worldMapToolOf(*name) : std::nullopt) {
    stage_->use(*known);
  }
}

void WorldMapCommands::goToLevel(const ui::UiValue& level) {
  const auto row = rowOf(level);
  if (stage_->tour() != nullptr && row && *row <= static_cast<std::size_t>(Level::Zone)) {
    stage_->tour()->browser().enterLevel(static_cast<Level>(*row));
  }
}

void WorldMapCommands::filter(const ui::UiValue& row) {
  if (const auto known = rowOf(row); known && stage_->tour() != nullptr) {
    stage_->tour()->filter(*known);
  }
}

void WorldMapCommands::showWay(const ui::UiValue& row) {
  if (const auto known = rowOf(row); known && stage_->tour() != nullptr) {
    stage_->tour()->showWay(*known);
  }
}

void WorldMapCommands::find(const ui::UiValue& row) {
  if (const auto known = rowOf(row); known && stage_->tour() != nullptr) {
    stage_->tour()->find(*known);
  }
}

void WorldMapCommands::write(const ui::UiValue& letter) {
  const auto* text = std::get_if<std::string>(&letter);
  if (text == nullptr || stage_->tour() == nullptr) {
    return;
  }
  WorldMapSearch& search = stage_->tour()->search();
  text->empty() ? search.erase() : search.write(*text);
}

void WorldMapCommands::showFriend(const ui::UiValue& row) {
  if (const auto known = rowOf(row)) {
    stage_->showFriend(*known);
  }
}

} // namespace dwe::app
