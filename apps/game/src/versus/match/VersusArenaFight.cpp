#include <dwe/core/log.hpp>
#include <dwe/render/map_camera.hpp>

#include "arena_view.hpp"
#include "battle_motion.hpp"
#include "versus/match/VersusArenaState.hpp"

namespace dwe::app::versus_arena {

void battleStarted(VersusArenaState& s, game::battle::Battle& battle) {
  prepare(s, battle);
  s.fight.shown = &battle;
  s.fight.lastFrame.reset();
  s.fight.effects.reset();
  s.fight.effectFrames = 0;
  if (s.world.sound) {
    // vs_scene.c: VS_initializeVS: VSLoadSounds, then each fighter's species bank.
    s.world.sound->startBattleBank();
    const std::array<std::string, 1> rival{s.world.drawn[1]};
    s.world.sound->useEnemyBanks(rival);
    s.fight.effects.emplace(*s.world.desc.files, *s.world.sound);
  } else {
    s.fight.effects.emplace(*s.world.desc.files);
  }
  if (const VersusArenaRig* rig = rigOf(s, battle)) {
    s.fight.effects->setBodies(*rig->bodies);
  }
  s.fight.effects->useRolls(battle.originalRolls(), &battle.hitParticles());
  // vs_combat.c: VS__combatSetup, as the tournament's STD_combatSetup: the arena's camera.
  s.fight.camera.emplace(arena(s).camera, game::tournament::MatchCamera::Kind::Versus);
  s.fight.attackFrames = {};
  s.fight.lastFrame = battle.state().frame;
  s.show.letters.reset();
  s.show.drawLetters.reset();
  s.show.endCamera.reset();
  s.show.timeUp.reset();
  s.show.winner.reset();
  startIntro(s, battle);
  core::logInfo("versus: the arena shows {} against {}", s.world.drawn[0], s.world.drawn[1]);
}

// STD_setupMoveExecution, as StoryTournament::noteMoveStarts: a fighter that starts a technique
// may take the camera.
void noteMoveStarts(VersusArenaState& s, const game::battle::Battle& battle) {
  const game::battle::BattleState& state = battle.state();
  const std::array<game::tournament::FightFigure, 2> figures = fightFiguresOf(battle);
  for (std::size_t i = 0; i < s.fight.attackFrames.size() && i < state.fighters.size(); ++i) {
    const game::battle::Fighter& fighter = state.fighters.at(i);
    std::optional<std::int32_t>& last = s.fight.attackFrames.at(i);
    if (!fighter.attack) {
      last.reset();
      continue;
    }
    const bool started = !last || fighter.attack->frame < *last;
    last = fighter.attack->frame;
    if (!started || fighter.attack->move == battle.moves().flattenedShot()) {
      continue;
    }
    const std::optional<std::size_t> focused = s.fight.camera->focused();
    s.fight.camera->moveStarted(
        i, static_cast<std::int32_t>(battle.moves().at(fighter.attack->move).range),
        focused ? figures.at(*focused).moveRange : std::nullopt, s.fight.cameraRolls);
  }
}

void battleFrame(VersusArenaState& s, const game::battle::Battle& battle,
                 std::span<const game::battle::BattleEvents> ticks) {
  if (&battle != s.fight.shown || s.show.phase != VersusArenaPhase::Fight) {
    return;
  }
  const game::battle::BattleState& state = battle.state();
  if (s.fight.lastFrame && *s.fight.lastFrame == state.frame) {
    // The time-up ends the battle on a step that plays no frame: its end still shows.
    endOnResult(s, battle);
    return;
  }
  s.fight.lastFrame = state.frame;
  if (s.fight.effects) {
    if (const render::MapCamera* camera = s.world.scene->camera()) {
      s.fight.effects->setView(effectViewOf(*camera));
    }
    for (const game::battle::BattleEvents& events : ticks) {
      s.fight.effects->frame(events, battle.moves());
      ++s.fight.effectFrames;
    }
  }
  // BTL_battleTickFrame: tickObjects, the field's effects among them.
  s.world.scene->fieldEffects().tickFrame();
  s.fight.figures = fighterFiguresOf(state, PartnerSoundSlot);
  if (state.fighters.size() > 1) {
    for (std::size_t i = 0; i < 2; ++i) {
      const game::battle::Fighter& fighter = state.fighters.at(i);
      s.show.standing.at(i) = arenaPointOf(fighter.position);
      s.show.bodies.at(i) = {.height = fighter.combatant.height,
                             .radius = fighter.combatant.radius};
      if (state.matchClock) {
        // VS_DAMAGE: the HP each side lost since the battle started.
        const std::int32_t start =
            i == 0 ? state.matchClock->partnerStartHp : state.matchClock->enemyStartHp;
        s.show.lost.at(i) = start - fighter.hp;
      }
    }
    // VS__checkEndCondition: a fighter fell with the other standing: the winner's letters and the
    // end camera (VS_addResultModelScene, the tournament's STD_startCameraIntro).
    const bool hostDown = state.fighters[0].defeated();
    const bool guestDown = state.fighters[1].defeated();
    if (!s.show.letters && !s.show.drawLetters && hostDown != guestDown) {
      startLetters(s, hostDown ? 1 : 0);
    }
  }
  if (s.show.letters) {
    s.show.letters->tick();
  }
  if (!tickEndCamera(s) && s.fight.camera && state.fighters.size() > 1) {
    bool busy = false;
    for (const game::battle::Fighter& fighter : state.fighters) {
      busy = busy || fighter.pose == game::battle::Pose::Attacking ||
             fighter.pose == game::battle::Pose::HitReaction;
    }
    noteMoveStarts(s, battle);
    s.fight.camera->tickFight(busy, s.fight.cameraRolls);
    s.show.view = s.fight.camera->view(fightFiguresOf(battle), std::nullopt);
  }
  showStage(s, s.show.view);
  showBattleEffects(*s.world.scene, s.fight.effects ? &*s.fight.effects : nullptr,
                    !battle.finished(), s.fight.effectFrames);
  showBattleStatus(*s.world.scene, &battle, s.world.desc.species, s.world.enemyNpcs,
                   &s.world.shotColumns);
  endOnResult(s, battle);
}

void endOnResult(VersusArenaState& s, const game::battle::Battle& battle) {
  if (battle.finished() && battle.result()) {
    // VS__deinitializeCombat: the battle's end.
    const game::battle::BattleResult& result = *battle.result();
    s.show.winner =
        result.draw
            ? std::nullopt
            : std::optional<std::size_t>{result.outcome == game::battle::Outcome::Victory ? 0 : 1};
    s.show.phase = VersusArenaPhase::Ending;
    s.show.endFrames = 0;
    const bool lettersShown = s.show.letters || s.show.drawLetters;
    s.show.endStep =
        result.timeUp && !lettersShown ? VersusArenaEndStep::TimeUp : VersusArenaEndStep::Letters;
    if (s.show.endStep == VersusArenaEndStep::Letters && !lettersShown) {
      startLetters(s, s.show.winner);
    }
  }
}

std::size_t loserShown(const VersusArenaState& s) {
  return s.show.letters && s.show.letters->winner() == 0 ? 1 : 0;
}

bool tickEndCamera(VersusArenaState& s) {
  if (!s.show.endCamera) {
    return false;
  }
  s.show.endCamera->tick();
  s.show.view = s.show.endCamera->view(s.show.standing.at(loserShown(s)), std::nullopt);
  return true;
}

} // namespace dwe::app::versus_arena
