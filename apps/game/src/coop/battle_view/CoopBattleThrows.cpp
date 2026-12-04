#include <dwe/screens/bag_view.hpp>

#include <string>
#include <variant>

#include "bag_slots.hpp"
#include "battle/screen/BattleScreenCommands.hpp"
#include "coop/battle_view/CoopBattleView.hpp"
#include "partner/menu/PartnerMenu.hpp"

namespace dwe::app {

CoopThrowFollower::Step CoopThrowFollower::follow(std::span<const game::coop::BattleThrow> throws) {
  Step step;
  for (const game::coop::BattleThrow& thrown : throws) {
    const bool landed = thrown.stage == game::coop::BattleThrowStage::Landed;
    if (started_.insert(thrown.serial).second && !landed) {
      step.started.push_back(thrown.thrower);
    }
    if (landed) {
      if (landed_.insert(thrown.serial).second) {
        step.landed.push_back(thrown);
      }
    } else if (!landed_.contains(thrown.serial)) {
      step.shown = thrown;
    }
  }
  return step;
}

void CoopThrowFollower::reset() {
  started_.clear();
  landed_.clear();
}

std::vector<std::string> CoopThrowPurse::due(std::span<const game::coop::BattleThrow> throws,
                                             game::coop::PlayerId self, std::uint32_t frame) {
  std::vector<std::string> items;
  for (const game::coop::BattleThrow& thrown : throws) {
    if (thrown.thrower == self && paid_.insert(thrown.serial).second) {
      items.push_back(thrown.item);
      asked_.reset();
    }
  }
  if (asked_ && frame - *asked_ > WaitFrames) {
    asked_.reset();
  }
  return items;
}

void CoopThrowPurse::reset() {
  asked_.reset();
  paid_.clear();
}

void showCoopHudBag(ui::Ui& ui, const screens::ScreenSettings& bag,
                    const screens::BattleView& hud) {
  screens::publish(ui, bag, screens::BagRevisionSetting);
  screens::publish(ui, screens::settingsOf(hud), screens::BattleRevisionSetting);
  ui.setSetting(screens::BagResultSetting, std::string{});
  ui.setSetting(PartnerMenuStartPageSetting, std::string{PartnerMenuItemsPage});
  ui.setSetting(PartnerMenuContextSetting, std::string{PartnerMenuBattleContext});
  ui.setSetting(BagThrowPickSetting, !hud.allies.empty());
  ui.show(PartnerMenuDocument, true);
}

std::int32_t CoopThrowPick::take() {
  const std::optional<std::size_t> target = lit_ ? lit_ : kept_;
  kept_.reset();
  return target ? static_cast<std::int32_t>(*target) + 1 : 0;
}

void closeCoopHudBag(ui::Ui& ui, CoopThrowPick& throwTarget) {
  throwTarget.close();
  ui.setSetting(PartnerMenuContextSetting, std::string{});
  ui.setSetting(BagThrowPickSetting, false);
  ui.hide(PartnerMenuDocument);
}

std::optional<std::size_t> coopHudThrownSlot(const ui::UiCommand& command) {
  const auto* number = std::get_if<double>(&command.value);
  if ((command.name != BattleThrowCommand && command.name != BagUseCommand) || number == nullptr) {
    return std::nullopt;
  }
  return slotOf(*number);
}

void closeFieldBag(ui::Ui& ui) {
  const ui::UiValue context = ui.setting(PartnerMenuContextSetting);
  const auto* name = std::get_if<std::string>(&context);
  if (ui.isVisible(PartnerMenuDocument) && (name == nullptr || *name != PartnerMenuBattleContext)) {
    ui.hide(PartnerMenuDocument);
  }
}

} // namespace dwe::app
