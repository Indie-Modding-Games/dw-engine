// An engine addition: the original has no online play (apps/docs/architecture/multiplayer.md, §6
// decision 3).
#include "coop/battles/GuestBattleHud.hpp"

#include <dwe/render/map_camera.hpp>
#include <dwe/screens/bag_view.hpp>
#include <dwe/screens/enemy_hp_bars.hpp>
#include <dwe/screens/screen_settings.hpp>
#include <dwe/session/inventory_adapter.hpp>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <string>
#include <variant>

#include "bag_slots.hpp"
#include "battle/screen/BattleScreen.hpp"
#include "coop/battle_view/CoopBattleView.hpp"
#include "coop/battles/GuestBattleDocument.hpp"
#include "field/scene/FieldParts.hpp"
#include "partner/menu/PartnerMenu.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {
namespace {

namespace coop = game::coop;

// The node the foes' bars point at (BattleScreen's), and a moved bar's show time in ticks.
constexpr std::uint32_t HudHpBarNode = 1;
constexpr std::uint64_t HudHpBarTicks = 180;

} // namespace

screens::BattleView GuestBattleHud::viewOf() const {
  const FollowedBattle& followed = *followed_;
  const coop::BattleRole role = followed.mirror.role().value_or(coop::BattleRole::Helper);
  return coopBattleViewOf({.begin = &*followed.mirror.running(),
                           .frame = &*followed.mirror.frame(),
                           .fighters = followed.fighters,
                           .role = role,
                           .self = followed.mirror.self(),
                           .partner = role != coop::BattleRole::Helper && followed.partner
                                          ? &*followed.partner
                                          : nullptr,
                           .moves = play_->coopMoves(),
                           .bagOpen = showing_.bag,
                           .throwTarget = followed.target.lit()},
                          play_->coopNameKeys());
}

void GuestBattleHud::publish() {
  const auto& running = followed_->mirror.running();
  const auto& frame = followed_->mirror.frame();
  const std::optional<std::string_view> phase =
      running && frame ? coopHudPhaseOf(frame->phase) : std::nullopt;
  if (!phase) {
    hide();
    return;
  }
  if (!showing_.hud) {
    screens::publish(*ui_,
                     screens::settingsOf(screens::BattleIntroView{}, running->enemyNpcs.size()),
                     screens::IntroRevisionSetting);
  }
  screens::publish(*ui_, screens::settingsOf(viewOf()), screens::BattleRevisionSetting);
  ui_->setSetting(BattlePhaseSetting, std::string{*phase});
  publishBars();
  if (!showing_.hud) {
    showing_.hud = true;
    menu_.open();
    bars_.reset();
    ui_->setSetting(BattleActiveSetting, true);
    ui_->show(BattleDocument, true);
  }
}

// Mirrors BattleScreen::publishHpBars.
void GuestBattleHud::publishBars() {
  const auto& running = followed_->mirror.running();
  const std::vector<coop::BattleFighterState>& fighters = followed_->fighters;
  std::vector<screens::EnemyHpBar> bars;
  const render::MapCamera* camera = play_->scene().parts().view.camera.camera();
  if (running && camera != nullptr && camera->viewportSize().y > 0.0F) {
    const double aspect = static_cast<double>(camera->viewportSize().x) /
                          static_cast<double>(camera->viewportSize().y);
    const ui::UiValue option = ui_->setting(screens::EnemyHpBarsAlwaysSetting);
    const auto* always = std::get_if<bool>(&option);
    const std::size_t enemies = running->enemyNpcs.size();
    foes_.resize(enemies + 1);
    for (std::size_t enemy = 1; enemy <= enemies && enemy < fighters.size(); ++enemy) {
      const coop::BattleFighterState& foe = fighters[enemy];
      FoeHp& seen = foes_[enemy];
      if (foe.hp != seen.hp) {
        seen.hitAt = seen.hp != 0 || seen.hitAt ? std::optional{tick_} : std::nullopt;
        seen.hp = foe.hp;
      }
      const bool recentlyHit = seen.hitAt && tick_ - *seen.hitAt < HudHpBarTicks;
      if (!screens::enemyHpBarShown({.always = followed_->folder || (always != nullptr && *always),
                                     .match = false,
                                     .recentlyHit = recentlyHit,
                                     .standing = foe.hp > 0 && !foe.down})) {
        continue;
      }
      const std::optional<glm::vec2> node =
          play_->scene().parts().battle.fighterViews.fighterNodeOnWindow(
              running->enemyNpcs[enemy - 1], HudHpBarNode);
      if (!node) {
        continue;
      }
      bars.push_back(screens::enemyHpBarOf({.enemy = enemy,
                                            .node = {.x = node->x, .y = node->y},
                                            .aspect = aspect,
                                            .hp = foe.hp,
                                            .maxHp = foe.maxHp}));
    }
  }
  screens::publish(*ui_, screens::settingsOf(bars), screens::HpBarsRevisionSetting);
}

void GuestBattleHud::step() {
  if (!showing_.hud) {
    return;
  }
  if (showing_.bag && !ui_->isVisible(PartnerMenuDocument)) {
    showing_.bag = false;
    closeCoopHudBag(*ui_, followed_->target);
    if (play_ != nullptr) {
      publish();
    }
  }
  menu_.step(true);
  bars_.step(menu_.active());
  screens::ScreenSettings settings = menu_.settings();
  std::ranges::move(bars_.settings(), std::back_inserter(settings));
  screens::publish(*ui_, settings, screens::CommandMenuRevisionSetting);
}

void GuestBattleHud::hide() {
  if (!showing_.hud) {
    return;
  }
  showing_.hud = false;
  if (showing_.bag) {
    showing_.bag = false;
    closeCoopHudBag(*ui_, followed_->target);
  }
  foes_.clear();
  ui_->setSetting(BattleActiveSetting, false);
  ui_->hide(BattleDocument);
}

bool GuestBattleHud::handle(const ui::UiCommand& command, const Act& act) {
  if (!showing_.hud) {
    return false;
  }
  if (command.name == BattleCommandName) {
    return act(CoopBattleOrderCommand, command.value);
  }
  if (command.name == BattleChargeCommand) {
    return act(CoopBattleCheerCommand, {});
  }
  if (command.name == BattleBagOpenCommand) {
    openBag();
    return true;
  }
  if (command.name == BattleBagCloseCommand) {
    ui_->hide(PartnerMenuDocument);
    return true;
  }
  // The bag is closed by the time its Use comes: here the Use throws, never feeds.
  if (command.name == BattleThrowCommand || command.name == BagUseCommand) {
    throwFromBag(command, act);
    return true;
  }
  return command.name == BattleCloseCommand || command.name == BattleEndCountCommand ||
         command.name == BattleEndCountedCommand;
}

void GuestBattleHud::throwFromBag(const ui::UiCommand& command, const Act& act) {
  session::InventoryAdapter* inventory = play_ != nullptr ? play_->coopInventory() : nullptr;
  const std::optional<std::size_t> slot = coopHudThrownSlot(command);
  if (inventory != nullptr && slot) {
    if (const std::optional<assets::ItemHandle> item =
            itemAt(inventory->inventory().slots(), slot)) {
      act(CoopBattleItemCommand, inventory->items().at(*item).id);
    }
  }
  showing_.bag = false;
  closeCoopHudBag(*ui_, followed_->target);
  if (play_ != nullptr) {
    publish();
  }
}

void GuestBattleHud::openBag() {
  const auto& frame = followed_->mirror.frame();
  session::InventoryAdapter* inventory = play_ != nullptr ? play_->coopInventory() : nullptr;
  if (!frame || !frame->bagAvailable || inventory == nullptr) {
    return;
  }
  showing_.bag = true;
  followed_->target.reset();
  publishPlayerPoint(*ui_, play_->scene());
  showCoopHudBag(*ui_,
                 screens::settingsOf(screens::bagViewOf(inventory->inventory(), inventory->items(),
                                                        play_->coopNameKeys(),
                                                        game::inventory::UseContext::Battle)),
                 viewOf());
}

} // namespace dwe::app
