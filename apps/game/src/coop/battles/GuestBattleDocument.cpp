// An engine addition: the original has no online play (apps/docs/architecture/multiplayer.md, §6
// decision 3).
#include "coop/battles/GuestBattleDocument.hpp"

#include <dwe/core/log.hpp>
#include <dwe/screens/name_keys.hpp>
#include <dwe/screens/screen_settings.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "battle/screen/BattleScreen.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {
namespace {

namespace coop = game::coop;

// A number the guest's document reads as none (no target picked, no countdown shown).
constexpr double NoTarget = -1.0;

std::string_view phaseName(coop::BattlePhase phase) {
  switch (phase) {
  case coop::BattlePhase::Intro:
    return "intro";
  case coop::BattlePhase::Fight:
    return "fight";
  case coop::BattlePhase::Victory:
    return "victory";
  case coop::BattlePhase::End:
    return "end";
  case coop::BattlePhase::Closing:
    return "closing";
  }
  return "fight";
}

std::string_view roleNameOf(std::optional<coop::BattleRole> role) {
  return role == coop::BattleRole::Starter ? "starter"
         : role == coop::BattleRole::Ally  ? "ally"
                                           : "helper";
}

std::optional<coop::BattleActionKind> actionKindOf(std::string_view command) {
  if (command == CoopBattleOrderCommand) {
    return coop::BattleActionKind::Command;
  }
  if (command == CoopBattleCheerCommand) {
    return coop::BattleActionKind::Cheer;
  }
  if (command == CoopBattleItemCommand) {
    return coop::BattleActionKind::ThrowItem;
  }
  if (command == CoopBattleCloseCommand) {
    return coop::BattleActionKind::CloseEnd;
  }
  return std::nullopt;
}

// The settings of the battle the guest follows that do not list anything.
screens::ScreenSettings headSettings(const FollowedBattle& followed, const CoopPeerLabel& starter) {
  const auto& frame = followed.mirror.frame();
  const auto& target = followed.target.lit();
  screens::ScreenSettings settings{
      {.name = "coop_battle.shown", .value = true},
      {.name = "coop_battle.role", .value = std::string{roleNameOf(followed.mirror.role())}},
      {.name = "coop_battle.phase",
       .value = std::string{phaseName(frame ? frame->phase : coop::BattlePhase::Intro)}},
      {.name = "coop_battle.command", .value = static_cast<double>(frame ? frame->command : 0)},
      {.name = "coop_battle.bag", .value = frame && frame->bagAvailable},
      {.name = "coop_battle.fighter_count", .value = static_cast<double>(followed.fighters.size())},
      {.name = "coop_battle.target", .value = target ? static_cast<double>(*target) : NoTarget}};
  settings.push_back(
      {.name = "coop_battle.waiting", .value = followed.mirror.waitingFor().has_value()});
  settings.push_back(
      {.name = "coop_battle.outcome",
       .value = std::string{coopOutcomeName(frame ? frame->outcome : std::nullopt)}});
  settings.push_back({.name = "coop_battle.starter.name", .value = starter.name});
  settings.push_back({.name = "coop_battle.starter.name_key", .value = starter.key});
  settings.push_back(
      {.name = "coop_battle.starter.number", .value = static_cast<double>(starter.number)});
  return settings;
}

// Whether fighter `index` is this player's partner: the fighters after the enemies are the
// allies, in begin.allies' order.
bool mineAt(const FollowedBattle& followed, std::size_t index) {
  const coop::BattleBegin& running = *followed.mirror.running();
  if (index == 0) {
    return followed.mirror.role() == coop::BattleRole::Starter;
  }
  const std::size_t enemies = running.enemyNpcs.size();
  const std::size_t ally = index - 1 - enemies;
  return index > enemies && ally < running.allies.size() &&
         running.allies[ally] == followed.mirror.self();
}

void addFighters(screens::ScreenSettings& settings, const FollowedBattle& followed,
                 const screens::NameKeys& names) {
  const coop::BattleBegin& running = *followed.mirror.running();
  const std::size_t enemies = running.enemyNpcs.size();
  for (std::size_t index = 0; index < followed.fighters.size(); ++index) {
    const coop::BattleFighterState& fighter = followed.fighters[index];
    const auto entry = [index](std::string_view field) {
      return screens::listEntryName("coop_battle.fighter", index, field);
    };
    settings.push_back({.name = entry("name_key"),
                        .value = index < running.species.size()
                                     ? names.species(running.species[index])
                                     : std::string{}});
    settings.push_back({.name = entry("hp"), .value = static_cast<double>(fighter.hp)});
    settings.push_back({.name = entry("max_hp"), .value = static_cast<double>(fighter.maxHp)});
    settings.push_back({.name = entry("down"), .value = fighter.down});
    settings.push_back({.name = entry("mp"), .value = static_cast<double>(fighter.mp)});
    settings.push_back({.name = entry("max_mp"), .value = static_cast<double>(fighter.maxMp)});
    settings.push_back({.name = entry("side"),
                        .value = std::string{index == 0 || index > enemies ? "partner" : "enemy"}});
    settings.push_back({.name = entry("mine"), .value = mineAt(followed, index)});
    settings.push_back({.name = entry("revive_seconds"),
                        .value = fighter.reviveSeconds > 0
                                     ? static_cast<double>(fighter.reviveSeconds)
                                     : NoTarget});
  }
}

void addOrders(screens::ScreenSettings& settings, const FollowedBattle& followed) {
  const auto& frame = followed.mirror.frame();
  const std::optional<coop::BattleRole> role = followed.mirror.role();
  std::size_t orders = 0;
  if (role && *role != coop::BattleRole::Helper && frame) {
    for (const std::uint8_t number : frame->menu) {
      const auto command = static_cast<game::battle::Command>(number);
      settings.push_back({.name = screens::listEntryName("coop_battle.order", orders, "command"),
                          .value = static_cast<double>(number)});
      settings.push_back({.name = screens::listEntryName("coop_battle.order", orders, "label_key"),
                          .value = coopOrderLabelKey(command, followed.folder)});
      ++orders;
    }
  }
  settings.push_back({.name = "coop_battle.order_count", .value = static_cast<double>(orders)});
}

void addItems(screens::ScreenSettings& settings, const PlaySession& play,
              const screens::NameKeys& names) {
  const auto items = play.coopThrowableItems();
  for (std::size_t index = 0; index < items.size(); ++index) {
    settings.push_back({.name = screens::listEntryName("coop_battle.item", index, "id"),
                        .value = items[index].first});
    settings.push_back({.name = screens::listEntryName("coop_battle.item", index, "name_key"),
                        .value = names.item(items[index].first)});
    settings.push_back({.name = screens::listEntryName("coop_battle.item", index, "count"),
                        .value = static_cast<double>(items[index].second)});
  }
  settings.push_back(
      {.name = "coop_battle.item_count", .value = static_cast<double>(items.size())});
}

} // namespace

void GuestBattleDocument::bind(PlaySession* play, CoopBattleLabelOf labelOf, std::uint64_t tick) {
  play_ = play;
  labelOf_ = std::move(labelOf);
  hud_.bind(play, tick);
}

void GuestBattleDocument::publish() {
  const auto& running = followed_->mirror.running();
  if (!running || play_ == nullptr) {
    return;
  }
  const screens::NameKeys names = play_->coopNameKeys();
  const CoopPeerLabel starter = labelOf_ ? labelOf_(running->starter) : CoopPeerLabel{};
  screens::ScreenSettings settings = headSettings(*followed_, starter);
  addFighters(settings, *followed_, names);
  addOrders(settings, *followed_);
  addItems(settings, *play_, names);
  screens::publish(*ui_, settings, CoopBattleRevisionSetting);
  hud_.publish();
  const auto& frame = followed_->mirror.frame();
  const bool endBox = frame && (frame->phase == coop::BattlePhase::End ||
                                frame->phase == coop::BattlePhase::Closing);
  if (endBox && (!documentShown_ || !ui_->isVisible(CoopBattleDocument))) {
    ui_->show(CoopBattleDocument, true);
    documentShown_ = true;
  } else if (!endBox && documentShown_) {
    documentShown_ = false;
    ui_->hide(CoopBattleDocument);
  }
}

bool GuestBattleDocument::handle(const ui::UiCommand& command) {
  const GuestBattleHud::Act act = [this](std::string_view name, const ui::UiValue& value) {
    return this->act(name, value);
  };
  return hud_.handle(command, act) || this->act(command.name, command.value);
}

bool GuestBattleDocument::act(std::string_view command, const ui::UiValue& value) {
  if (command == CoopBattleTargetCommand) {
    pickTarget(value);
    return true;
  }
  const std::optional<coop::BattleActionKind> kind = actionKindOf(command);
  if (!kind) {
    return false;
  }
  std::int32_t number = 0;
  std::string item;
  if (const auto* given = std::get_if<double>(&value)) {
    number = static_cast<std::int32_t>(*given);
  } else if (const auto* text = std::get_if<std::string>(&value)) {
    item = *text;
  }
  if (*kind == coop::BattleActionKind::ThrowItem) {
    // Paid from this player's bag once the host throws it (GuestBattles::followPurse); the target
    // is the fighter's number + 1, 0 for its own or the fighting one.
    if (!mayThrow(item)) {
      return true;
    }
    followed_->purse.asked(followed_->mirror.frame()->frame);
    number = followed_->target.take();
  }
  if (auto action = followed_->mirror.action(*kind, number, std::move(item))) {
    followed_->actions.push_back(std::move(*action));
  }
  return true;
}

bool GuestBattleDocument::mayThrow(const std::string& item) const {
  const auto& frame = followed_->mirror.frame();
  if (play_ != nullptr && frame && frame->bagAvailable && followed_->purse.canAsk() &&
      std::ranges::any_of(play_->coopThrowableItems(),
                          [&](const auto& stack) { return stack.first == item; })) {
    return true;
  }
  core::logInfo("coop: the throw of {} is refused here (bag {}, a throw awaits {})", item,
                frame && frame->bagAvailable ? "free" : "busy", !followed_->purse.canAsk());
  return false;
}

void GuestBattleDocument::press(const input::InputState& input) {
  FollowedBattle& followed = *followed_;
  if (!followed.mirror.running() || !followed.watching) {
    return;
  }
  if (hud_.bagOpen() && (input.wasPressed("tab_previous") || input.wasPressed("tab_next"))) {
    followed.target.pick(coopNextThrowTarget(
        *followed.mirror.running(), followed.mirror.role().value_or(coop::BattleRole::Helper),
        followed.mirror.self(), followed.target.lit(), input.wasPressed("tab_next") ? 1 : -1,
        followed.fighters));
    publish();
  }
  if (!input.wasPressed("extra")) {
    return;
  }
  // The square button calls this player's partner's finisher, and charges (or cheers for) a
  // finisher under way.
  const auto& frame = followed.mirror.frame();
  const bool commands = followed.mirror.role() != coop::BattleRole::Helper;
  const bool calls = commands && !(frame && frame->finisherCharging);
  if (auto action = followed.mirror.action(
          calls ? coop::BattleActionKind::Command : coop::BattleActionKind::Cheer,
          calls ? static_cast<std::int32_t>(game::battle::Command::Finisher) : 0)) {
    followed.actions.push_back(std::move(*action));
  }
}

// The partner the guest's next items fly to: a partner's number picks it, the same again or any
// other number picks none.
void GuestBattleDocument::pickTarget(const ui::UiValue& value) {
  const auto* number = std::get_if<double>(&value);
  const auto& running = followed_->mirror.running();
  CoopThrowPick& target = followed_->target;
  if (number == nullptr || !running || *number < 0.0) {
    target.reset();
  } else {
    const auto index = static_cast<std::size_t>(*number);
    const std::size_t enemies = running->enemyNpcs.size();
    const bool partner = index < followed_->fighters.size() && (index == 0 || index > enemies);
    target.pick(partner && target.lit() != index ? std::optional<std::size_t>{index}
                                                 : std::nullopt);
  }
  publish();
}

void GuestBattleDocument::hide() {
  hud_.hide();
  if (!documentShown_) {
    return;
  }
  documentShown_ = false;
  ui_->setSetting("coop_battle.shown", false);
  ui_->hide(CoopBattleDocument);
}

} // namespace dwe::app
