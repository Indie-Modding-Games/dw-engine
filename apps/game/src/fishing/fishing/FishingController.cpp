#include "FishingController.hpp"

#include <CoreLog.hpp>
#include <NameKeys.hpp>

#include <cstddef>
#include <format>
#include <optional>
#include <variant>

#include "common.hpp"

namespace dwe::app {
namespace {

constexpr std::string_view BaitsSetting = "fishing_baits";
constexpr std::string_view BaitNamePrefix = "fishing_bait_name.";
constexpr std::string_view BaitCountPrefix = "fishing_bait_count.";

} // namespace

bool FishingController::active() const {
  const game::fishing::Fishing* water = fishing_->fishing();
  return (water != nullptr && water->fishing()) || notices_.shown();
}

void FishingController::openBaitMenu() {
  baits_ = fishing_->tackle().baits();
  const screens::NameKeys names{nullptr, &inventory_->items(), nullptr};
  ui_->setSetting(BaitsSetting, static_cast<double>(baits_.size()));
  for (std::size_t index = 0; index < baits_.size(); ++index) {
    ui_->setSetting(std::format("{}{}", BaitNamePrefix, index), names.item(baits_[index].item));
    ui_->setSetting(std::format("{}{}", BaitCountPrefix, index),
                    static_cast<double>(baits_[index].count));
  }
  ui_->show(FishingBaitDocument, true);
}

void FishingController::fish() {
  game::fishing::Fishing* water = fishing_->fishing();
  const std::optional<game::fishing::Rod> rod = fishing_->tackle().bestRod();
  if (water == nullptr || active() || !rod ||
      fishing_->availability() != session::FishingAvailability::Ready) {
    return;
  }
  ui_->hide(MenuDocument);
  water->start(*rod, fishing_->boosts());
  core::logDebug("[port:fishing] initializeFishing (game_menu.c:2217): the rod is out");
}

void FishingController::chooseBait(const ui::UiValue& value) {
  ui_->hide(FishingBaitDocument);
  std::optional<std::int32_t> bait;
  if (const double* index = std::get_if<double>(&value);
      index != nullptr && *index >= 0.0 && static_cast<std::size_t>(*index) < baits_.size()) {
    bait = fishing_->tackle().itemNumber(baits_[static_cast<std::size_t>(*index)].item);
  }
  if (game::fishing::Fishing* water = fishing_->fishing()) {
    water->chooseBait(bait);
  }
}

void FishingController::noBait() {
  ui_->hide(FishingBaitDocument);
  if (game::fishing::Fishing* water = fishing_->fishing()) {
    water->chooseBait(std::nullopt);
  }
}

} // namespace dwe::app
