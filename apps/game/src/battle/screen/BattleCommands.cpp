#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/map_document.hpp>
#include <dwe/core/error.hpp>
#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>
#include <dwe/core/yaml.hpp>
#include <dwe/game/battle/battle.hpp>
#include <dwe/game/battle/player_retreat.hpp>
#include <dwe/game/battle/text_keys.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/game/inventory/use.hpp>
#include <dwe/game/story/story_ports.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/render/map_camera.hpp>
#include <dwe/screens/bag_view.hpp>
#include <dwe/screens/battle_intro.hpp>
#include <dwe/screens/battle_view.hpp>
#include <dwe/screens/command_menu.hpp>
#include <dwe/screens/command_shout.hpp>
#include <dwe/screens/damage_numbers.hpp>
#include <dwe/screens/death_countdown.hpp>
#include <dwe/screens/enemy_hp_bars.hpp>
#include <dwe/screens/finisher_gauge.hpp>
#include <dwe/screens/partner_bars.hpp>
#include <dwe/screens/stun_signs.hpp>
#include <dwe/session/battle_adapter.hpp>
#include <dwe/session/battle_effects.hpp>
#include <dwe/session/field_items_adapter.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/inventory_adapter.hpp>
#include <dwe/session/session_music.hpp>
#include <dwe/ui/ui.hpp>

#include <glm/common.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

#include "bag_slots.hpp"
#include "battle/screen/BattleScreenSteps.hpp"
#include "battle_scene_view.hpp"
#include "battle_trigger.hpp"
#include "core/ui/Messages.hpp"
#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"
#include "partner/menu/PartnerMenu.hpp"

namespace dwe::app {

namespace {

// battle_ui.c: tickBitBox and renderPostBattleStatsBox: the end box's count, a sound for each point
// and bit, and another once the bits are all in; both in slot 0.
constexpr std::int64_t EndCountSound = 0x16;
constexpr std::int64_t EndCountedSound = 0x17;
// command_shout.c: BTL_drawCommandShout hangs the shout where the player's node 4 shows
// (getEntityScreenPos(ENTITY_TABLE[0], 4)).
constexpr std::uint32_t ShoutNode = 4;

} // namespace

namespace battle_steps {

bool handle(BattleScreenState& s, const ui::UiCommand& command) {
  // Nothing is taken until the fight starts (BTL_handleBattleIntro reads no buttons), but a Folder
  // battle's stance (an engine improvement): the partner can be held back before it charges.
  if (s.opening.intro && !openingStance(s, command) &&
      (command.name == BattleCommandName || command.name == BattleChargeCommand ||
       command.name == BattleBagOpenCommand || command.name == BattleThrowCommand)) {
    return true;
  }
  if (command.name == BattleCommandName) {
    const auto* number = std::get_if<double>(&command.value);
    // Each player commands their own partner: a visitor's takes its player's commands
    // (commandFromPlayer); in its battle this player commands its own ally, if it fights.
    if (s.fight.battle && number != nullptr && s.coop.localFighter) {
      const auto chosen = static_cast<game::battle::Command>(static_cast<int>(*number));
      if (auto taken = s.fight.battle->command(chosen, *s.coop.localFighter); !taken) {
        core::logInfo("{}", core::formatMessage(messages::BattleCommandRefused,
                                                game::battle::commandTextKey(chosen),
                                                taken.error().message));
      } else if (*s.coop.localFighter == game::battle::PartnerId) {
        shout(s, chosen);
      }
    }
    return true;
  }
  if (command.name == BattleChargeCommand) {
    if (s.fight.battle) {
      // Another player's finisher takes this player's press as a cheer (co-op).
      const game::battle::FinisherState& finisher = s.fight.battle->state().finisher;
      // A duelist charges only its own finisher; a duel's spectator does nothing.
      if (s.coop.duelRival &&
          (!s.coop.localFighter || (finisher.fighter && finisher.fighter != s.coop.localFighter))) {
        return true;
      }
      if (!finisher.fighter || finisher.fighter == s.coop.localFighter) {
        s.fight.battle->pressFinisherCharge();
      } else {
        s.fight.battle->cheerFinisher();
      }
    }
    return true;
  }
  if (command.name == BattleBagOpenCommand) {
    openBag(s);
    return true;
  }
  if (command.name == BattleBagCloseCommand) {
    if (s.fight.battle) {
      s.fight.battle->closeBag(s.coop.localFighter.value_or(game::battle::PartnerId));
      publish(s);
    }
    return true;
  }
  // inventory.c: tickInventoryUI: in battle the bag's Use throws the item (startThrowingItem) once
  // the bag's boxes have closed, where the field's feeds it.
  if (command.name == BattleThrowCommand || (command.name == BagUseCommand && s.fight.battle)) {
    if (const auto* number = std::get_if<double>(&command.value); number != nullptr) {
      throwItem(s, *number);
    }
    return true;
  }
  if (command.name == BattleCloseCommand) {
    close(s);
    return true;
  }
  if (command.name == BattleEndCountCommand) {
    // battle_ui.c: tickBitBox, renderPostBattleStatsBox: a point or a bit counted (one a frame,
    // so not logged).
    playSound(s, EndCountSound);
    return true;
  }
  if (command.name == BattleEndCountedCommand) {
    core::logDebug("[port:audio] tickBitBox (battle_ui.c:448): the bits are in; "
                   "playSound(0, 0x17)");
    playSound(s, EndCountedSound);
    return true;
  }
  return false;
}

void pressFinisher(BattleScreenState& s) {
  // Nothing is taken while the battle opens, as for the strip's commands, nor from the helper of a
  // visitor's battle; in co-op it calls this player's own partner's finisher.
  if (!s.fight.battle || s.opening.intro || !s.coop.localFighter) {
    return;
  }
  // Before the gauge is full the button does nothing, as in the original.
  if (auto taken = s.fight.battle->command(game::battle::Command::Finisher, *s.coop.localFighter);
      !taken) {
    core::logDebug(
        "{}", core::formatMessage(messages::BattleCommandRefused,
                                  game::battle::commandTextKey(game::battle::Command::Finisher),
                                  taken.error().message));
  } else if (*s.coop.localFighter == game::battle::PartnerId) {
    shout(s, game::battle::Command::Finisher);
  }
}

screens::NameKeys names(const BattleScreenState& s) {
  return {s.desc.species, s.desc.inventory != nullptr ? &s.desc.inventory->items() : nullptr,
          &s.desc.battle->catalog()};
}

void publish(const BattleScreenState& s) {
  if (!s.fight.battle) {
    return;
  }
  screens::BattleView view = screens::battleViewOf(
      *s.fight.battle, names(s), s.coop.localFighter.value_or(game::battle::PartnerId));
  if (s.coop.duelRival && !s.coop.localFighter) {
    view.menu.clear();
  }
  screens::publish(*s.desc.ui, screens::settingsOf(view), screens::BattleRevisionSetting);
}

void openBag(BattleScreenState& s) {
  if (!s.fight.battle) {
    return;
  }
  if (auto opened = s.fight.battle->openBag(s.coop.localFighter.value_or(game::battle::PartnerId));
      !opened) {
    core::logInfo("{}", core::formatMessage(messages::BattleBagRefused, opened.error().message));
    return;
  }
  // inventory.c: selectOptionMenu: in battle only the items of a battle colour can be thrown.
  screens::publish(*s.desc.ui,
                   screens::settingsOf(
                       screens::bagViewOf(s.desc.inventory->inventory(), s.desc.inventory->items(),
                                          names(s), game::inventory::UseContext::Battle,
                                          s.desc.inventory->favoriteFood(*s.desc.session))),
                   screens::BagRevisionSetting);
  publish(s);
  // addInventoryUI opens the field's bag (createInventoryView), growing from the player as there.
  if (s.desc.scene != nullptr) {
    publishPlayerPoint(*s.desc.ui, *s.desc.scene);
  }
  s.desc.ui->setSetting(screens::BagResultSetting, std::string{});
  s.desc.ui->setSetting(PartnerMenuStartPageSetting, std::string{PartnerMenuItemsPage});
  s.desc.ui->setSetting(PartnerMenuContextSetting, std::string{PartnerMenuBattleContext});
  s.desc.ui->show(PartnerMenuDocument, true);
  s.hud.bagShown = true;
}

void syncBag(BattleScreenState& s) {
  if (!s.hud.bagShown) {
    return;
  }
  const game::battle::FighterId own = s.coop.localFighter.value_or(game::battle::PartnerId);
  const bool open = s.fight.battle && s.fight.battle->bagOpen(own);
  if (!s.desc.ui->isVisible(PartnerMenuDocument)) {
    s.hud.bagShown = false;
    s.desc.ui->setSetting(PartnerMenuContextSetting, std::string{});
    if (open) {
      s.fight.battle->closeBag(own);
      publish(s);
    }
  } else if (!open) {
    s.hud.bagShown = false;
    s.desc.ui->setSetting(PartnerMenuContextSetting, std::string{});
    s.desc.ui->hide(PartnerMenuDocument);
  }
}

void throwItem(BattleScreenState& s, double slot) {
  if (!s.fight.battle) {
    return;
  }
  const std::optional<assets::ItemHandle> item =
      itemAt(s.desc.inventory->inventory().slots(), slotOf(slot));
  if (!item) {
    core::logInfo("{}",
                  core::formatMessage(messages::BattleThrowRefused, slot, messages::EmptyBagSlot));
    return;
  }
  // In a visitor's battle this player throws at its own partner, when it fights (co-op).
  const game::battle::FighterId own = s.coop.localFighter.value_or(game::battle::PartnerId);
  auto thrown = own == game::battle::PartnerId
                    ? s.desc.battle->throwItem(*s.fight.battle, *item)
                    : s.desc.battle->throwItem(*s.fight.battle, *item, own, throwTargetOf(s, own));
  if (!thrown) {
    core::logInfo("{}",
                  core::formatMessage(messages::BattleThrowRefused, slot, thrown.error().message));
  } else if (thrown->outcome != game::inventory::UseOutcome::Used) {
    core::logInfo(
        "{}", core::formatMessage(messages::BattleThrowRefused, slot, messages::ItemNotThrowable));
  } else {
    core::logInfo("{}", core::formatMessage(messages::BattleItemThrown,
                                            s.desc.inventory->items().at(*item).id));
    startThrow(s, *item, own);
  }
  publish(s);
}

// The partner's bars tick with the strip (battle_hud.c: BTL_tickPartnerStatusBars reads
// BTL_COMMAND_MENU_ACTIVE) and go with it (BTL_removePartnerStatusBars follows its closing).
void stepMenu(BattleScreenState& s, bool fighting) {
  if (!s.hud.menu.shown()) {
    return;
  }
  s.hud.menu.step(fighting);
  s.hud.bars.step(s.hud.menu.active());
  publishMenu(s);
}

void publishMenu(const BattleScreenState& s) {
  screens::ScreenSettings settings = s.hud.menu.settings();
  std::ranges::move(s.hud.bars.settings(), std::back_inserter(settings));
  screens::publish(*s.desc.ui, settings, screens::CommandMenuRevisionSetting);
}

// After the fight the strip stays, still counting its frames, through the victory, the end box and
// the enemies' exit; then it goes back up and the battle ends (battle_main.c:777:
// while (BTL_isCommandMenuClosed() == 0) BTL_battleTickFrame()).
void tickMenu(BattleScreenState& s, double seconds) {
  if (!s.hud.menu.shown() && !s.fight.closing) {
    s.hud.menuSeconds = 0.0;
    return;
  }
  s.hud.menuSeconds += seconds;
  while (s.hud.menuSeconds >= IntroFrameSeconds) {
    s.hud.menuSeconds -= IntroFrameSeconds;
    if (s.fight.closing && s.hud.menu.closed()) {
      s.fight.closing = false;
      s.hud.menuSeconds = 0.0;
      publishMenu(s);
      core::logDebug("[port:battle] BTL_isCommandMenuClosed (command_menu.c:328): the strip is up; "
                     "the battle ends");
      s.desc.ui->hide(BattleDocument);
      endExit(s);
      return;
    }
    stepMenu(s, false);
    stepShout(s);
  }
}

void closeMenu(BattleScreenState& s) {
  s.hud.menu.close();
  s.fight.closing = true;
  s.hud.menuSeconds = 0.0;
  core::logDebug("[port:battle] BTL_deinitializeCombat (battle_main.c:777): the command strip goes "
                 "back up");
}

// battle_tick.c (the player's battle tick): a command the partner takes (with an enemy still
// standing) is shouted at once (BTL_drawCommandShout), over where the player's node 4 shows then.
void shout(BattleScreenState& s, game::battle::Command command) {
  if (!s.fight.battle || s.fight.battle->state().livingEnemies() == 0) {
    return;
  }
  std::optional<screens::WindowFraction> node;
  double aspect = 1.0;
  if (s.desc.scene != nullptr) {
    if (const std::optional<glm::vec2> shown =
            s.desc.scene->parts().battle.fighterViews.playerNodeOnWindow(ShoutNode)) {
      node = screens::WindowFraction{.x = shown->x, .y = shown->y};
    }
    if (const render::MapCamera* camera = s.desc.scene->parts().view.camera.camera();
        camera != nullptr && camera->viewportSize().y > 0.0F) {
      aspect = static_cast<double>(camera->viewportSize().x) /
               static_cast<double>(camera->viewportSize().y);
    }
  }
  const bool remapped =
      s.fight.battle->system() == game::battle::BattleSystemId::Folder &&
      game::battle::folderCommandTextKey(command) != game::battle::commandTextKey(command);
  s.hud.shout.shout(
      remapped ? std::string{game::battle::folderCommandTextKey(command)}
               : screens::shoutTextKey(command, s.fight.battle->state().partner(), names(s)),
      node, aspect);
  core::logDebug("[port:battle] BTL_drawCommandShout (command_shout.c:54): command {}{}",
                 static_cast<int>(command), node ? "" : " off the camera");
  publishShout(s);
}

// BTL_renderCommandShout counts its frames as the battle's frames are drawn, through the victory
// and the end box too.
void stepShout(BattleScreenState& s) {
  if (!s.hud.shout.shown()) {
    return;
  }
  s.hud.shout.step();
  publishShout(s);
}

void publishShout(const BattleScreenState& s) {
  screens::publish(*s.desc.ui, s.hud.shout.settings(), screens::ShoutRevisionSetting);
}

} // namespace battle_steps

} // namespace dwe::app
