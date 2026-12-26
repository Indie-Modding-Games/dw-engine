#include <Battle.hpp>
#include <BattleAdapter.hpp>
#include <BattleCombatant.hpp>
#include <BattleEffects.hpp>
#include <BattleIntro.hpp>
#include <BattleJoining.hpp>
#include <BattleView.hpp>
#include <CommandShout.hpp>
#include <CoopProtocol.hpp>
#include <CoreError.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <DamageNumbers.hpp>
#include <DigimonTable.hpp>
#include <FieldFeature.hpp>
#include <FieldItemsAdapter.hpp>
#include <FieldNpcs.hpp>
#include <FieldParts.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <MapDocument.hpp>
#include <MapTable.hpp>
#include <PlayerRetreat.hpp>
#include <PlayerTrail.hpp>
#include <ScreensCommandMenu.hpp>
#include <ScreensDeathCountdown.hpp>
#include <ScreensEnemyHpBars.hpp>
#include <ScreensFinisherGauge.hpp>
#include <ScreensPartnerBars.hpp>
#include <ScreensStunSigns.hpp>
#include <SessionMusic.hpp>
#include <Ui.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "battle/screen/BattleScreenSteps.hpp"
#include "battle_trigger.hpp"
#include "core/ui/Messages.hpp"

namespace dwe::app {
namespace {

// battle_main.c: BTL_handleVictorySequence: the beaten enemies get up, and in a fight that could be
// fled they walk off; the stance a fixed fight's fighters stand in instead.
constexpr std::uint32_t GetUpClip = 0x2c;
constexpr std::uint32_t WalkClip = 0x24;
constexpr std::uint32_t StanceClip = 0x21;
// battle_main.c:948 and battle_setup.c:238 set animFlag 4 on an NPC that walks off: battle_tick.c:
// NPCEntityTickBattle then ticks its animation twice a frame, so its clip, and the root motion
// that moves it, run at twice their pace.
constexpr float RunOffPace = 2.0F;
// The original walks them until they are off screen, with no limit; a leaver that cannot get there
// (its walk clip has no motion) stops the exit after this long.
constexpr double ExitGuardSeconds = 10.0;

// The battle names the map's NPCs by slot (MapDocument::npcs index): NPCs can share a script id.
const assets::MapNpc* recordOf(const FieldFeature& scene, std::int32_t npc) {
  const auto& records = scene.queries().map().npcs;
  return npc >= 0 && std::cmp_less(npc, records.size()) ? &records[static_cast<std::size_t>(npc)]
                                                        : nullptr;
}

std::optional<glm::vec3> positionOf(const FieldFeature& scene, std::int32_t npc) {
  return npc >= 0 ? scene.field().npcs().roster().positionAt(static_cast<std::size_t>(npc))
                  : std::nullopt;
}

auto npcSlots(const FieldFeature& scene) {
  return std::views::iota(std::int32_t{0},
                          static_cast<std::int32_t>(scene.queries().map().npcs.size()));
}

// battle_main.c:944 and battle_setup.c:238: a leaver turns toward its record's flee point.
void faceFleePoint(const FieldFeature& scene, Leaver& leaver) {
  if (const assets::MapNpc* record = recordOf(scene, leaver.npc); record != nullptr) {
    const glm::vec3 flee = assets::toWorldPosition(record->flee);
    leaver.figure.yaw =
        assets::yawOfDirection({flee.x - leaver.figure.x, 0.0F, flee.z - leaver.figure.z});
  }
}

void walkForward(FighterFigure& figure, float step) {
  const glm::vec3 forward = assets::forwardOfYaw(figure.yaw);
  figure.x += forward.x * step;
  figure.z += forward.z * step;
}

// Every NPC a battle takes off stays off until the map loads again (isOnMap 0).
bool unload(FieldFeature& scene, std::int32_t npc, game::field::NpcAbsence why) {
  return npc >= 0 &&
         scene.field().npcs().absences().takeOffUntilReload(static_cast<std::size_t>(npc), why);
}

} // namespace

namespace battle_steps {

// map.c: entityIsOffScreen(entity, 0x140, 0xf0): no corner of the box its species' radius and
// height make around it shows in the window.
bool offScreen(const BattleScreenState& s, std::int32_t npc, float x, float z) {
  const FieldFeature& scene = *s.desc.scene;
  const std::optional<glm::vec3> position = positionOf(scene, npc);
  const assets::MapNpc* record = recordOf(scene, npc);
  if (!position || record == nullptr) {
    return true;
  }
  const assets::DigimonRow* row = s.desc.species != nullptr && record->digimon
                                      ? s.desc.species->find(*record->digimon)
                                      : nullptr;
  const float radius = row != nullptr ? static_cast<float>(row->radius) : 0.0F;
  const float height = row != nullptr ? static_cast<float>(row->height) : 0.0F;
  return !scene.parts().view.camera.boxOnScreen({x, position->y, z}, radius, height);
}

std::vector<std::int32_t> npcsOnScreen(const BattleScreenState& s) {
  std::vector<std::int32_t> shown;
  // A stage that hides the map (a tournament arena: removeMapEntities) shows none of its NPCs.
  if (s.desc.scene == nullptr || s.desc.scene->parts().queries.stage().sceneryHidden) {
    return shown;
  }
  for (const std::int32_t npc : npcSlots(*s.desc.scene)) {
    const std::optional<glm::vec3> position = positionOf(*s.desc.scene, npc);
    if (position && !offScreen(s, npc, position->x, position->z)) {
      shown.push_back(npc);
    }
  }
  return shown;
}

// btl.c: handleBattleStart, in a battle with no predefined enemies: the other NPCs on screen, in
// the map's order, roll by the flee table (game::battle::rollJoiningEnemies) whether they join the
// one the player touched. On the maps isScreenConcave names, one with a wall on the straight line
// of cells (map.c: isLinearPathBlocked) from the player or from the partner does not roll. Only
// NPCs with a species that can fight are asked: the engine needs their stats to make an enemy.
std::vector<std::int32_t> joiningNpcs(BattleScreenState& s, std::int32_t touched, bool fixedFight) {
  std::vector<std::int32_t> joined;
  if (s.desc.scene == nullptr || s.desc.species == nullptr || s.desc.battle == nullptr) {
    return joined;
  }
  const FieldFeature& scene = *s.desc.scene;
  const game::field::Field& field = scene.field();
  const game::battle::BattleRules& rules = s.desc.battle->tables().rules();
  const assets::MapTable* maps = scene.queries().mapTable();
  const assets::MapEntry* entry = maps != nullptr ? maps->find(field.terrain().mapId()) : nullptr;
  const bool concave = (entry != nullptr && entry->concave) ||
                       std::ranges::contains(rules.joining.concaveMaps, field.terrain().mapId());
  const assets::CollisionCell player =
      assets::collisionCellAt(field.actors().host().state().position);
  const assets::CollisionCell partner =
      assets::collisionCellAt(field.actors().partner().state().position);
  std::vector<std::int32_t> askedNpcs;
  std::vector<game::battle::DigimonType> asked;
  for (const std::int32_t npc : npcsOnScreen(s)) {
    const assets::MapNpc* record = recordOf(scene, npc);
    const std::optional<glm::vec3> position = positionOf(scene, npc);
    if (npc == touched || record == nullptr || !position || !canFight(*record, *s.desc.species)) {
      continue;
    }
    const assets::CollisionCell cell = assets::collisionCellAt(*position);
    if (concave && (game::field::isCellLineBlocked(field.terrain().collision(), player, cell) ||
                    game::field::isCellLineBlocked(field.terrain().collision(), partner, cell))) {
      continue;
    }
    askedNpcs.push_back(npc);
    asked.push_back(game::battle::combatantOf(*s.desc.species->find(*record->digimon)).type);
  }
  if (asked.empty()) {
    return joined;
  }
  const assets::DigimonRow* partnerRow =
      s.desc.species->find(s.desc.session->care().partnerView().species);
  std::vector<std::string> carried;
  if (s.desc.inventory != nullptr) {
    for (const std::optional<game::inventory::Stack>& stack :
         s.desc.inventory->inventory().slots()) {
      if (stack) {
        carried.push_back(s.desc.inventory->items().at(stack->item).id);
      }
    }
  }
  const game::battle::JoinContext context{
      .partnerType = partnerRow != nullptr ? game::battle::combatantOf(*partnerRow).type
                                           : game::battle::DigimonType::None,
      .inventory = carried,
      .scripted = fixedFight};
  const std::vector<bool> joins =
      game::battle::rollJoiningEnemies(rules, context, asked, s.desc.session->random());
  for (std::size_t index = 0; index < joins.size(); ++index) {
    if (joins[index]) {
      joined.push_back(askedNpcs[index]);
    }
  }
  core::logDebug("[port:battle] handleBattleStart (btl.c:264): isScreenConcave={}, {} of {} "
                 "NPCs on screen join",
                 concave, joined.size(), asked.size());
  return joined;
}

// The walk clip's own ground speed (its root motion moves the entity, animFlag 4); the battle's
// walk when the clip carries none.
float walkSpeed(const BattleScreenState& s, std::int32_t npc) {
  if (const auto entity =
          npc >= 0 ? s.desc.scene->field().npcs().roster().entityAt(static_cast<std::size_t>(npc))
                   : std::nullopt) {
    if (const float speed =
            s.desc.scene->parts().actors.actorAnimation.clipGroundSpeed(*entity, WalkClip);
        speed > 0.0F) {
      return speed;
    }
  }
  return static_cast<float>(s.desc.battle->tables().rules().timing.walkSpeed *
                            game::battle::FramesPerSecond);
}

// battle_main.c:944-949: the leaver plays its walk, which moves it (animFlag 4), facing its flee
// point.
void startWalk(const BattleScreenState& s, Leaver& leaver) {
  faceFleePoint(*s.desc.scene, leaver);
  leaver.figure.clip = WalkClip;
  ++leaver.figure.starts;
  leaver.figure.frozen = false;
  leaver.figure.pace = RunOffPace;
  leaver.walking = true;
  core::logDebug("[port:battle] BTL_handleVictorySequence (battle_main.c:944): NPC {} walks to its "
                 "flee point",
                 leaver.npc);
}

// battle_main.c: BTL_handleVictorySequence after the end box. A fixed fight's enemies stand and
// stay; otherwise they get up and walk off. The NPCs on screen that were not fighting ran off as
// it started (startFlight).
void startExit(BattleScreenState& s) {
  if (s.desc.scene == nullptr || !s.fight.won) {
    return;
  }
  BattleExit exit;
  for (std::size_t index = 1; index < s.fight.figures.size() && index <= s.fight.enemyNpcs.size();
       ++index) {
    FighterFigure& figure = s.fight.figures[index];
    figure.clip = s.fight.fixedFight ? StanceClip : GetUpClip;
    ++figure.starts;
    figure.frozen = false;
    const std::int32_t npc = s.fight.enemyNpcs[index - 1];
    if (!s.fight.fixedFight && positionOf(*s.desc.scene, npc)) {
      exit.leavers.push_back({.npc = npc, .figure = figure, .walking = false});
    }
  }
  core::logDebug("[port:battle] BTL_handleVictorySequence (battle_main.c:921): the enemies "
                 "startAnimation({:#x}){}",
                 GetUpClip, s.fight.fixedFight ? "; a fixed fight's stand (0x21) and stay" : "");
  if (!s.fight.fixedFight) {
    s.leave.enemiesLeft = true;
  }
  if (exit.leavers.empty()) {
    return;
  }
  for (Leaver& leaver : exit.leavers) {
    s.desc.scene->parts().battle.fighters.holdFighter(leaver.npc, leaver.figure);
  }
  s.leave.exit = std::move(exit);
}

// battle_setup.c: BTL_handleBattleIntro:228-245: every NPC on screen that is not an enemy plays
// its walk at twice its pace (animFlag 4), facing its flee point, and the opening waits until all
// of them are off screen.
void startFlight(BattleScreenState& s) {
  s.leave.fleers.clear();
  s.leave.fleeSeconds = 0.0;
  if (s.desc.scene == nullptr || s.coop.duelRival) {
    return;
  }
  // btl.c: handleBattleStart:277/303: an NPC off the screen as the battle starts is off the map
  // (isOnMap = 0) until endExit. A stage that hides the map shows none of its NPCs and keeps them.
  if (!s.desc.scene->parts().queries.stage().sceneryHidden && !s.coop.npcsMirrored) {
    std::int32_t gone = 0;
    for (const std::int32_t npc : npcSlots(*s.desc.scene)) {
      if (std::ranges::contains(s.leave.onScreenAtStart, npc) ||
          std::ranges::contains(s.fight.enemyNpcs, npc)) {
        continue;
      }
      if (s.desc.scene->field().npcs().absences().takeOffUntilReload(
              static_cast<std::size_t>(npc), game::field::NpcAbsence::Unseen)) {
        ++gone;
      }
    }
    core::logDebug("[port:battle] handleBattleStart (btl.c:277): {} NPCs off the screen leave "
                   "the map",
                   gone);
  }
  for (const std::int32_t npc : s.leave.onScreenAtStart) {
    const auto position = positionOf(*s.desc.scene, npc);
    if (!position || std::ranges::contains(s.fight.enemyNpcs, npc)) {
      continue;
    }
    Leaver leaver{.npc = npc,
                  .figure = {.x = position->x,
                             .z = position->z,
                             .yaw = 0.0F,
                             .clip = WalkClip,
                             .starts = 0,
                             .frozen = false},
                  .walking = false};
    faceFleePoint(*s.desc.scene, leaver);
    leaver.figure.starts = 1;
    leaver.figure.pace = RunOffPace;
    leaver.walking = true;
    s.desc.scene->parts().battle.fighters.holdFighter(npc, leaver.figure);
    s.leave.fleers.push_back(leaver);
  }
  core::logDebug("[port:battle] BTL_handleBattleIntro (battle_setup.c:237): {} NPCs not fighting "
                 "run to their flee points; NPCEntityTickBattle (battle_tick.c:308) ticks their "
                 "animation twice",
                 s.leave.fleers.size());
}

// btl.c: handleBattleStart: setFleeBubble(i, 1) over every NPC on screen that does not fight; its
// mark hangs where the anger mark does (renderFleeBubble), `lift` over its species' height.
std::vector<screens::AngerAnchor> runOffAnchors(const BattleScreenState& s, float lift) {
  std::vector<screens::AngerAnchor> anchors;
  if (s.desc.scene == nullptr) {
    return anchors;
  }
  for (const std::int32_t npc : s.leave.onScreenAtStart) {
    if (std::ranges::contains(s.fight.enemyNpcs, npc) || anchors.size() >= screens::FleeMarkSlots) {
      continue;
    }
    const std::optional<glm::vec3> position = positionOf(*s.desc.scene, npc);
    const assets::MapNpc* record = recordOf(*s.desc.scene, npc);
    if (!position || record == nullptr) {
      continue;
    }
    const assets::DigimonRow* row = s.desc.species != nullptr && record->digimon
                                        ? s.desc.species->find(*record->digimon)
                                        : nullptr;
    glm::vec3 at = *position;
    at.y += (row != nullptr ? static_cast<float>(row->height) : 0.0F) + lift;
    const std::optional<glm::vec2> fraction =
        s.desc.scene->parts().view.camera.worldToWindowFraction(at);
    anchors.push_back(
        fraction ? screens::AngerAnchor{screens::WindowFraction{.x = fraction->x, .y = fraction->y}}
                 : std::nullopt);
  }
  return anchors;
}

// One frame of the opening for the NPCs running off; true once none shows (battle_setup.c:289-296).
bool stepFlight(BattleScreenState& s, double seconds) {
  if (s.leave.fleers.empty()) {
    return true;
  }
  s.leave.fleeSeconds += seconds;
  bool allOff = true;
  for (Leaver& leaver : s.leave.fleers) {
    walkForward(leaver.figure,
                walkSpeed(s, leaver.npc) * leaver.figure.pace * static_cast<float>(seconds));
    if (!offScreen(s, leaver.npc, leaver.figure.x, leaver.figure.z)) {
      allOff = false;
    }
    s.desc.scene->parts().battle.fighters.holdFighter(leaver.npc, leaver.figure);
  }
  if (!allOff && s.leave.fleeSeconds >= ExitGuardSeconds) {
    core::logWarning("{}", core::formatMessage(messages::ExitTimedOut, ExitGuardSeconds));
    return true;
  }
  return allOff;
}

// battle_setup.c:315-318: the NPCs that ran off leave the map (isOnMap 0) for the rest of the
// battle; the end of it keeps them off (BTL_battleMain:783-808: they were on screen as it began).
void endFlight(BattleScreenState& s) {
  if (s.desc.scene == nullptr) {
    s.leave.fleers.clear();
    return;
  }
  for (const Leaver& leaver : std::exchange(s.leave.fleers, {})) {
    if (takeOff(s, leaver.npc)) {
      core::logDebug("[port:battle] BTL_handleBattleIntro (battle_setup.c:316): NPC slot {} off "
                     "the map",
                     leaver.npc);
    }
  }
}

void tickExit(BattleScreenState& s, double seconds) {
  FieldFeature& scene = *s.desc.scene;
  s.leave.exit->seconds += seconds;
  bool allOff = true;
  for (Leaver& leaver : s.leave.exit->leavers) {
    if (!leaver.walking) {
      // battle_main.c:943: the get-up has played (animFlag 1 off) before the walk starts.
      if (scene.parts().battle.fighterViews.fighterPlayedThrough(leaver.npc, leaver.figure)) {
        startWalk(s, leaver);
      }
    } else {
      walkForward(leaver.figure, walkSpeed(s, leaver.npc) * static_cast<float>(seconds));
    }
    if (!offScreen(s, leaver.npc, leaver.figure.x, leaver.figure.z)) {
      allOff = false;
    }
    scene.parts().battle.fighters.holdFighter(leaver.npc, leaver.figure);
  }
  if (!allOff && s.leave.exit->seconds < ExitGuardSeconds) {
    return;
  }
  if (!allOff) {
    core::logWarning("{}", core::formatMessage(messages::ExitTimedOut, ExitGuardSeconds));
  }
  core::logDebug("[port:battle] BTL_handleVictorySequence (battle_main.c:956): every leaver is off "
                 "screen");
  s.leave.exit.reset();
  closeMenu(s);
}

// battle_main.c:783-808: the field takes the fighters back; of the NPCs on screen when the battle
// started, a fight that could be fled takes every one off the map, a fixed fight all but its
// fighters (they stay for the scene that follows, as mayo00's Agumon does). The ones that were off
// the screen are back.
void endExit(BattleScreenState& s) {
  if (s.desc.scene != nullptr) {
    // The player's battle stance gives way to the field's own clips.
    s.desc.scene->parts().actors.playerSceneClip.playPlayerSceneClip(std::nullopt);
    for (const auto& [npc, species] : std::exchange(s.leave.evolvedNpcs, {})) {
      if (auto shown = s.desc.scene->parts().actors.speciesModels.showNpcSpecies(npc, species);
          !shown) {
        core::logWarning("battle: the evolved enemy keeps its new look: {}", shown.error().message);
      }
    }
    s.desc.scene->parts().battle.fighters.releaseFighters(s.fight.fixedFight);
    for (const std::int32_t npc : std::exchange(s.leave.onScreenAtStart, {})) {
      const bool enemy = std::ranges::contains(s.fight.enemyNpcs, npc);
      if ((s.fight.fixedFight && enemy) || (s.coop.npcsMirrored && !enemy)) {
        continue;
      }
      if (takeOff(s, npc)) {
        core::logDebug("[port:battle] BTL_battleMain (battle_main.c:{}): NPC slot {} off the map",
                       s.fight.fixedFight ? 794 : 806, npc);
      }
    }
    const std::size_t back = s.desc.scene->field().npcs().absences().returnUnseen();
    core::logDebug("[port:battle] BTL_battleMain (battle_main.c:820/833): {} NPCs that were off "
                   "the screen are back",
                   back);
  }
  s.fight.figures.clear();
  if (session::SessionMusic* music = s.desc.session->audio().music(); music != nullptr) {
    music->battle().leave(std::exchange(s.fight.won, false));
  }
}

bool takeOff(BattleScreenState& s, std::int32_t npc) {
  const auto why = std::ranges::contains(s.fight.enemyNpcs, npc)
                       ? game::field::NpcAbsence::Beaten
                       : game::field::NpcAbsence::Bystander;
  if (!unload(*s.desc.scene, npc, why)) {
    return false;
  }
  s.coop.leftMap.push_back(npc);
  return true;
}

} // namespace battle_steps
} // namespace dwe::app
