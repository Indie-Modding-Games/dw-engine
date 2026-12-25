#include <AssetId.hpp>
#include <BagView.hpp>
#include <Battle.hpp>
#include <BattleAdapter.hpp>
#include <BattleEffects.hpp>
#include <BattleIntro.hpp>
#include <BattleTextKeys.hpp>
#include <BattleView.hpp>
#include <CommandShout.hpp>
#include <CoopProtocol.hpp>
#include <CoreError.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <CoreYaml.hpp>
#include <DamageNumbers.hpp>
#include <DigimonTable.hpp>
#include <FieldFeature.hpp>
#include <FieldItemsAdapter.hpp>
#include <FieldParts.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <InventoryUse.hpp>
#include <LocalizationCatalog.hpp>
#include <MapCamera.hpp>
#include <MapDocument.hpp>
#include <PlayerRetreat.hpp>
#include <ScreensCommandMenu.hpp>
#include <ScreensDeathCountdown.hpp>
#include <ScreensEnemyHpBars.hpp>
#include <ScreensFinisherGauge.hpp>
#include <ScreensPartnerBars.hpp>
#include <ScreensStunSigns.hpp>
#include <SessionMusic.hpp>
#include <StoryPorts.hpp>
#include <Ui.hpp>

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
#include "partner/menu/PartnerMenu.hpp"

namespace dwe::app {

namespace {

// battle_main.c: BTL_renderEnemyHPBars points each bar at the enemy's model node 1
// (getEntityScreenPos(entity, 1)).
constexpr std::uint32_t HpBarNode = 1;

// How the hit's technique's specialty fares against the defender's (the damage arrows).
std::int32_t advantageOfHit(const BattleScreenState& s, const game::battle::BattleEvent& event) {
  const game::battle::Battle& battle = *s.fight.battle;
  if (!event.move || event.fighter >= battle.state().fighters.size()) {
    return 0;
  }
  const game::battle::BattleRules& rules = battle.rules();
  const std::int32_t sum =
      game::battle::affinitySum(rules.affinity, battle.moves().at(*event.move).special,
                                battle.state().fighters.at(event.fighter).combatant.specials);
  return game::battle::advantageOf(sum, rules.damage.affinityDivisor);
}

std::optional<screens::WindowFraction> feetOf(const BattleScreenState& s,
                                              game::battle::FighterId fighter) {
  if (s.desc.scene == nullptr || (fighter > 0 && fighter > s.fight.fighterNpcs.size())) {
    return std::nullopt;
  }
  const std::optional<std::int32_t> npc =
      fighter == 0 ? std::nullopt : std::optional<std::int32_t>{s.fight.fighterNpcs[fighter - 1]};
  const std::optional<glm::vec2> shown =
      s.desc.scene->parts().battle.fighterViews.fighterFeetOnWindow(npc);
  return shown ? std::optional{screens::WindowFraction{.x = shown->x, .y = shown->y}}
               : std::nullopt;
}

void followFighters(BattleScreenState& s) {
  for (std::size_t fighter = 0; fighter < screens::DamageNumbers::Fighters; ++fighter) {
    s.hud.numbers.follow(fighter, feetOf(s, fighter));
  }
}

} // namespace

namespace battle_steps {

// battle_main.c: BTL_tickAttackHits adds the damage of a hit, and of a blocked melee attack, over
// the fighter it reached (addEntityText(entity, slot, 0, dmg, 0)), BTL_tickStatusEffects the
// poison's in its own tint (colour 0xc); a miss and a blocked ranged attack show none. What a
// thrown item heals (item.c: handleHPHealingItem, handleMPHealingItem, handleRestore,
// handleDoubleFloppy) and what a support move raises (BTL_buffStats) show in green (colour 0xb)
// with the stat's icon. Each number goes with its fighter's feet, as the original's versus mode has
// it (renderEntityText, GAME_STATE 4): its other battles leave the number where the feet were, far
// from a fighter that runs off. renderEntityText draws it on the same frame.
void stepNumbers(BattleScreenState& s, const game::battle::BattleEvents& frame) {
  using game::battle::EventKind;
  using screens::NumberColour;
  using screens::NumberIcon;
  for (const game::battle::BattleEvent& event : frame) {
    NumberColour colour = NumberColour::Gain;
    NumberIcon icon = NumberIcon::None;
    std::int32_t advantage = 0;
    switch (event.kind) {
    case EventKind::AttackHit:
      colour = NumberColour::Plain;
      advantage = advantageOfHit(s, event);
      break;
    case EventKind::AttackBlocked:
      if (event.amount <= 0) {
        continue;
      }
      colour = NumberColour::Plain;
      advantage = advantageOfHit(s, event);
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
    const std::optional<screens::WindowFraction> feet = feetOf(s, event.fighter);
    s.hud.numbers.add(event.fighter, event.amount, colour, feet, icon, advantage);
    core::logDebug("[port:battle] addEntityText (entity_text.c:96): fighter={} value={} colour={} "
                   "icon={}{}",
                   event.fighter, event.amount, static_cast<int>(colour), static_cast<int>(icon),
                   feet ? "" : " off the camera");
  }
  followFighters(s);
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
  screens::ScreenSettings settings = screens::settingsOf(s.hud.numbers.shown());
  settings.push_back(screens::advantagesOf(s.hud.numbers.shown()));
  screens::publish(*s.desc.ui, settings, screens::DamageRevisionSetting);
}

// Between the battle's frames the numbers go on with their fighters, and with smooth motion along
// their bounce.
void publishNumbersBetween(BattleScreenState& s) {
  if (s.desc.scene == nullptr || s.hud.numbers.shown().empty()) {
    return;
  }
  followFighters(s);
  const bool smooth = s.desc.scene->field().actors().timing().smoothMotion();
  const float progress =
      smooth ? static_cast<float>(std::min(s.hud.numbersShownFor / IntroFrameSeconds, 1.0)) : 1.0F;
  screens::ScreenSettings settings = screens::settingsOf(s.hud.numbers, progress);
  settings.push_back(screens::advantagesOf(s.hud.numbers.shown()));
  screens::publish(*s.desc.ui, settings, screens::DamageRevisionSetting);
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
