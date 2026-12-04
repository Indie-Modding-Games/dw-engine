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

// battle_main.c: BTL_renderEnemyHPBars points each bar at the enemy's model node 1
// (getEntityScreenPos(entity, 1)).
constexpr std::uint32_t HpBarNode = 1;

} // namespace

namespace battle_steps {

// battle_main.c: BTL_tickAttackHits adds the damage of a hit, and of a blocked melee attack, over
// the fighter it reached (addEntityText(entity, slot, 0, dmg, 0)), BTL_tickStatusEffects the
// poison's in its own tint (colour 0xc); a miss and a blocked ranged attack show none. What a
// thrown item heals (item.c: handleHPHealingItem, handleMPHealingItem, handleRestore,
// handleDoubleFloppy) and what a support move raises (BTL_buffStats) show in green (colour 0xb)
// with the stat's icon. Each number stays where the fighter's feet showed as it was added
// (setCombatTextPosition: the battle's GAME_STATE is 1, not the versus mode's 4 that follows the
// fighter). renderEntityText draws it on the same frame.
void stepNumbers(BattleScreenState& s, const game::battle::BattleEvents& frame) {
  using game::battle::EventKind;
  using screens::NumberColour;
  using screens::NumberIcon;
  for (const game::battle::BattleEvent& event : frame) {
    NumberColour colour = NumberColour::Gain;
    NumberIcon icon = NumberIcon::None;
    switch (event.kind) {
    case EventKind::AttackHit:
      colour = NumberColour::Plain;
      break;
    case EventKind::AttackBlocked:
      if (event.amount <= 0) {
        continue;
      }
      colour = NumberColour::Plain;
      break;
    case EventKind::PoisonDamage:
      colour = NumberColour::Poison;
      break;
    case EventKind::HpRestored:
      icon = NumberIcon::Hp;
      break;
    case EventKind::MpRestored:
      icon = NumberIcon::Mp;
      break;
    case EventKind::OffenseRaised:
      icon = NumberIcon::Offense;
      break;
    case EventKind::DefenseRaised:
      icon = NumberIcon::Defense;
      break;
    case EventKind::SpeedRaised:
      icon = NumberIcon::Speed;
      break;
    default:
      continue;
    }
    std::optional<screens::WindowFraction> feet;
    if (s.desc.scene != nullptr &&
        (event.fighter == 0 || event.fighter <= s.fight.fighterNpcs.size())) {
      const std::optional<std::int32_t> npc =
          event.fighter == 0 ? std::nullopt
                             : std::optional<std::int32_t>{s.fight.fighterNpcs[event.fighter - 1]};
      if (const std::optional<glm::vec2> shown =
              s.desc.scene->parts().battle.fighterViews.fighterFeetOnWindow(npc)) {
        feet = screens::WindowFraction{.x = shown->x, .y = shown->y};
      }
    }
    s.hud.numbers.add(event.fighter, event.amount, colour, feet, icon);
    core::logDebug("[port:battle] addEntityText (entity_text.c:96): fighter={} value={} colour={} "
                   "icon={}{}",
                   event.fighter, event.amount, static_cast<int>(colour), static_cast<int>(icon),
                   feet ? "" : " off the camera");
  }
  s.hud.numbers.step();
  s.hud.numbersShownFor = 0.0;
  publishNumbers(s);
}

// After the battle the numbers left go on at the battle's rate until the last one goes.
void tickNumbers(BattleScreenState& s, double seconds) {
  if (s.hud.numbers.empty() && s.hud.numbers.shown().empty()) {
    s.hud.numbersSeconds = 0.0;
    return;
  }
  s.hud.numbersSeconds += seconds;
  while (s.hud.numbersSeconds >= IntroFrameSeconds) {
    s.hud.numbersSeconds -= IntroFrameSeconds;
    s.hud.numbers.step();
    s.hud.numbersShownFor = s.hud.numbersSeconds;
  }
  publishNumbers(s);
}

void publishNumbers(const BattleScreenState& s) {
  screens::publish(*s.desc.ui, screens::settingsOf(s.hud.numbers.shown()),
                   screens::DamageRevisionSetting);
}

void publishNumbersBetween(const BattleScreenState& s) {
  if (s.desc.scene == nullptr || !s.desc.scene->field().smoothMotion() || !s.hud.numbers.moving()) {
    return;
  }
  const auto progress =
      static_cast<float>(std::min(s.hud.numbersShownFor / IntroFrameSeconds, 1.0));
  screens::publish(*s.desc.ui, screens::settingsOf(s.hud.numbers, progress),
                   screens::DamageRevisionSetting);
}

// battle_main.c: BTL_addEnemyHPBars, as the battle starts, adds the one object that draws the bars:
// BTL_renderEnemyHPBars draws, every frame, the bar of each enemy whose bar shows
// (Battle::hpBarShown) beside where its model's node 1 projects (getEntityScreenPos(entity, 1)), so
// the bar follows the enemy. BTL_deinitializeCombat takes them all away (BTL_removeEnemyHPBars).
void setEnemyHpBars(BattleScreenState& s, bool always) {
  s.hud.enemyHpBarsAlways = always;
  s.desc.ui->setSetting(screens::EnemyHpBarsAlwaysSetting, always);
  if (s.fight.battle) {
    publishHpBars(s);
  }
}

namespace {

std::vector<screens::EnemyHpBar> enemyHpBarsOf(const BattleScreenState& s,
                                               const render::MapCamera* camera) {
  std::vector<screens::EnemyHpBar> bars;
  if (s.fight.battle && camera != nullptr && camera->viewportSize().y > 0.0F) {
    const double aspect = static_cast<double>(camera->viewportSize().x) /
                          static_cast<double>(camera->viewportSize().y);
    const auto& fighters = s.fight.battle->state().fighters;
    const bool match = s.fight.battle->state().matchClock.has_value();
    // A Folder battle keeps every foe's bar, the mark its letter and the orders go by.
    const bool always =
        s.hud.enemyHpBarsAlways || s.fight.battle->system() == game::battle::BattleSystemId::Folder;
    for (game::battle::FighterId id = 1; id < fighters.size() && id <= s.fight.enemyNpcs.size();
         ++id) {
      const game::battle::Fighter& enemy = fighters[id];
      if (!screens::enemyHpBarShown({.always = always,
                                     .match = match,
                                     .recentlyHit = s.fight.battle->hpBarShown(id),
                                     .standing = enemy.hp > 0 && !enemy.fainted})) {
        continue;
      }
      const std::optional<glm::vec2> node =
          s.desc.scene->parts().battle.fighterViews.fighterNodeOnWindow(s.fight.enemyNpcs[id - 1],
                                                                        HpBarNode);
      if (!node) {
        continue;
      }
      bars.push_back(screens::enemyHpBarOf({.enemy = id,
                                            .node = {.x = node->x, .y = node->y},
                                            .aspect = aspect,
                                            .hp = enemy.hp,
                                            .maxHp = enemy.stats.maxHp}));
    }
  }
  return bars;
}

// std_main.c: STD_renderPlayerMarker: each mark over node 1 of its fighter, moved right by
// VIEWPORT_DISTANCE * (radius / 2) / (otz * 4), half the species' radius at the node's depth.
std::vector<screens::PlayerMarker> playerMarkersOf(const BattleScreenState& s,
                                                   const render::MapCamera* camera) {
  std::vector<screens::PlayerMarker> markers;
  if (!s.fight.battle || camera == nullptr || s.desc.species == nullptr) {
    return markers;
  }
  const auto& fighters = s.fight.battle->state().fighters;
  if (fighters.size() <= 1 || s.fight.enemyNpcs.empty() ||
      !screens::marksShown(s.fight.battle->state().matchClock.has_value(),
                           fighters[0].combatant.species, fighters[1].combatant.species)) {
    return markers;
  }
  const assets::DigimonRow* row = s.desc.species->find(fighters[0].combatant.species);
  const float half = row != nullptr ? static_cast<float>(row->radius) / 2.0F : 0.0F;
  const std::array<std::optional<std::int32_t>, 2> npcs{std::nullopt, s.fight.enemyNpcs[0]};
  for (std::size_t id = 0; id < npcs.size(); ++id) {
    if (const std::optional<glm::vec2> node =
            s.desc.scene->parts().battle.fighterViews.fighterNodeOnWindow(npcs.at(id), HpBarNode,
                                                                          half)) {
      markers.push_back({.fighter = id, .anchor = {.x = node->x, .y = node->y}});
    }
  }
  return markers;
}

void anchorDeathCountdown(BattleScreenState& s, const render::MapCamera* camera,
                          game::battle::FighterId own, std::optional<std::int32_t> timer) {
  // command_menu.c: BTL_tickDeathCountdown, BTL_renderDeathCountdown: the countdown over the fallen
  // partner, where its node 1 showed as the countdown was added (BTL_addDeathCountdown).
  if (!timer) {
    s.hud.deathCountdownAnchor.reset();
  } else if (!s.hud.deathCountdownAnchor && camera != nullptr && camera->viewportSize().y > 0.0F) {
    if (const std::optional<glm::vec2> node =
            s.desc.scene->parts().battle.fighterViews.fighterNodeOnWindow(npcOfFighter(s, own),
                                                                          HpBarNode)) {
      s.hud.deathCountdownAnchor = screens::deathCountdownAnchorOf(
          {.x = node->x, .y = node->y}, static_cast<double>(camera->viewportSize().x) /
                                            static_cast<double>(camera->viewportSize().y));
    }
  }
}

// command_menu.c: BTL_initializeFinisherChargeup, BTL_renderFinisherChargeup: the charge gauge
// over the partner while its finisher's aura lasts, where the point its species' height and
// FinisherGaugeLift over its place showed as the aura started.
void anchorFinisherGauge(BattleScreenState& s, const render::MapCamera* camera,
                         game::battle::FighterId own) {
  const bool charging = s.fight.battle && s.fight.battle->state().finisher.charging &&
                        s.fight.battle->state().finisher.fighter == own;
  if (!charging) {
    s.hud.finisherGaugeCorner.reset();
  } else if (!s.hud.finisherGaugeCorner && camera != nullptr && camera->viewportSize().y > 0.0F) {
    const game::battle::Fighter& partner = s.fight.battle->state().fighters.at(own);
    const assets::DigimonRow* row =
        s.desc.species != nullptr ? s.desc.species->find(partner.combatant.species) : nullptr;
    const float lift =
        static_cast<float>((row != nullptr ? row->height : 0) + screens::FinisherGaugeLift);
    if (const std::optional<glm::vec2> point =
            s.desc.scene->parts().view.camera.worldToWindowFraction(
                {static_cast<float>(partner.position.x), lift,
                 static_cast<float>(partner.position.z)})) {
      s.hud.finisherGaugeCorner = screens::finisherGaugeCornerOf(
          {.x = point->x, .y = point->y}, static_cast<double>(camera->viewportSize().x) /
                                              static_cast<double>(camera->viewportSize().y));
    }
  }
}

} // namespace

void publishHpBars(BattleScreenState& s) {
  const render::MapCamera* camera =
      s.desc.scene != nullptr ? s.desc.scene->parts().view.camera.camera() : nullptr;
  const std::vector<screens::EnemyHpBar> bars = enemyHpBarsOf(s, camera);
  const std::vector<screens::PlayerMarker> markers = playerMarkersOf(s, camera);
  const game::battle::FighterId own = s.coop.localFighter.value_or(game::battle::PartnerId);
  const std::optional<std::int32_t> timer =
      s.fight.battle ? screens::deathCountdownTimerOf(*s.fight.battle, own) : std::nullopt;
  anchorDeathCountdown(s, camera, own, timer);
  anchorFinisherGauge(s, camera, own);
  // The stun signs the field draws over the fighters, which the bars keep off.
  std::vector<screens::WindowFraction> stunSigns;
  double stunAspect = 1.0;
  if (s.fight.battle && camera != nullptr && camera->viewportSize().y > 0.0F) {
    stunAspect = static_cast<double>(camera->viewportSize().x) /
                 static_cast<double>(camera->viewportSize().y);
    for (const glm::vec2 foot : s.desc.scene->parts().battle.fighterViews.stunSignsOnWindow()) {
      stunSigns.push_back({.x = foot.x, .y = foot.y});
    }
  }
  screens::ScreenSettings settings = screens::settingsOf(bars);
  std::ranges::move(screens::finisherGaugeSettingsOf(s.hud.finisherGaugeCorner),
                    std::back_inserter(settings));
  std::ranges::move(screens::settingsOf(markers), std::back_inserter(settings));
  std::ranges::move(screens::stunSignSettingsOf(stunSigns, stunAspect),
                    std::back_inserter(settings));
  std::ranges::move(
      screens::settingsOf(s.hud.deathCountdownAnchor ? screens::deathCountdownLookOf(*timer)
                                                     : std::nullopt,
                          s.hud.deathCountdownAnchor.value_or(screens::WindowFraction{})),
      std::back_inserter(settings));
  screens::publish(*s.desc.ui, settings, screens::HpBarsRevisionSetting);
}

} // namespace battle_steps

} // namespace dwe::app
