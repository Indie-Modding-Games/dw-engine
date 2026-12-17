// An engine addition: the original has no online play (apps/docs/architecture/multiplayer.md, §6
// decision 3).
#include "coop/battles/GuestBattleScene.hpp"

#include <FieldParts.hpp>
#include <FighterFigure.hpp>
#include <InventoryAdapter.hpp>
#include <MapCamera.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include "coop/battles/BattleFigures.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {
namespace {

namespace coop = game::coop;

constexpr std::uint32_t GuestPlayerThrowClip = 6;
constexpr std::uint32_t GuestThrowHandNode = 9;
// The guest is not told how long a stun lasts: its rings turn until the frames say it is over.
constexpr std::int32_t GuestStunFrames = 0x7FFF;
// The most frames one shown frame catches up.
constexpr std::uint32_t MaxCatchUpFrames = 20;

StatusBody bodyOf(const PlaySession& play, std::optional<std::int32_t> npc,
                  const std::string& species) {
  StatusBody body{.npc = npc, .height = 0, .radius = 0, .conditionFx = std::nullopt};
  if (const assets::DigimonTable* table = play.speciesTable()) {
    if (const assets::DigimonRow* row = table->find(species)) {
      body.height = row->height;
      body.radius = row->radius;
    }
  }
  return body;
}

} // namespace

void GuestBattleScene::start(PlaySession& play, const coop::BattleBegin& begin) {
  shown_.frame.reset();
  shown_.sounds = coopBattleSoundsOf(begin, self());
  play.useCoopBattleSounds(shown_.sounds.enemies, shown_.sounds.partners);
  shown_.glowBodies.clear();
  const auto speciesAt = [&begin](std::size_t fighter) {
    return fighter < begin.species.size() ? begin.species[fighter] : std::string{};
  };
  shown_.glowBodies.push_back(bodyOf(play, std::nullopt, speciesAt(0)));
  for (std::size_t enemy = 0; enemy < begin.enemyNpcs.size(); ++enemy) {
    shown_.glowBodies.push_back(bodyOf(play, begin.enemyNpcs[enemy], speciesAt(enemy + 1)));
  }
  for (std::size_t ally = 0; ally < begin.allies.size(); ++ally) {
    shown_.glowBodies.push_back(bodyOf(play, allyFighterSlot(begin.allies[ally]),
                                       speciesAt(1 + begin.enemyNpcs.size() + ally)));
  }
  shown_.throws.reset();
  shown_.glows.emplace();
  shown_.effects.start(begin,
                       {.files = play.files(),
                        .sound = play.coopSound(),
                        .moves = play.coopMoves(),
                        .rules = play.coopEffectRules(),
                        .species = play.speciesTable()},
                       play.scene());
}

bool GuestBattleScene::show(PlaySession& play, bool duel) {
  stepThrowClips(play);
  const auto& frame = followed_->mirror.frame();
  if (!frame || (shown_.frame && *shown_.frame == frame->frame)) {
    return false;
  }
  const std::uint32_t frames = shown_.frame && frame->frame > *shown_.frame
                                   ? std::min(frame->frame - *shown_.frame, MaxCatchUpFrames)
                                   : 1U;
  shown_.frame = frame->frame;
  if (!frame->fighters.empty()) {
    followed_->fighters = frame->fighters;
  }
  for (const coop::BattleFigure& figure : frame->figures) {
    const std::optional<std::int32_t> npc = figure.slot == coop::PartnerFigureSlot
                                                ? std::nullopt
                                                : std::optional<std::int32_t>{figure.slot};
    FighterFigure held = fighterOf(figure);
    held.soundSlot = shown_.sounds.slotOf(figure.slot);
    static_cast<void>(play.scene().parts().battle.fighters.holdFighter(npc, held));
  }
  const std::vector<coop::BattleFighterState>& fighters = followed_->fighters;
  for (std::size_t fighter = 0; fighter < fighters.size() && fighter < shown_.glowBodies.size();
       ++fighter) {
    if (fighters[fighter].ranOff) {
      static_cast<void>(play.scene().parts().battle.fighters.holdFighter(
          shown_.glowBodies[fighter].npc, FighterFigure{.ranOff = true}));
    }
  }
  followThrows(play, *frame, frames);
  shown_.effects.follow(*frame, play.scene());
  if (!duel) {
    lookAtBattle(play, *frame, frames);
  }
  return true;
}

void GuestBattleScene::showStatuses(const coop::BattleFrame& frame) {
  for (const CoopStatusFollower::Change& change : shown_.statuses.follow(frame)) {
    if (change.hide) {
      shown_.glows->hide(change.fighter, *change.hide);
    }
    if (change.show) {
      shown_.glows->show(shown_.glows->ownRolls(), change.fighter, *change.show, GuestStunFrames);
    }
  }
}

void GuestBattleScene::followThrows(PlaySession& play, const coop::BattleFrame& frame,
                                    std::uint32_t frames) {
  FieldFeature& scene = play.scene();
  const CoopThrowFollower::Step step = shown_.throws.follow(frame.throws);
  for (const coop::PlayerId thrower : step.started) {
    const bool playing =
        thrower == self()
            ? (scene.parts().actors.playerSceneClip.playPlayerSceneClip(GuestPlayerThrowClip), true)
            : scene.parts().coop.coopBodies.playCoopPlayerClip(thrower, GuestPlayerThrowClip);
    if (playing && !std::ranges::contains(shown_.throwing, thrower)) {
      shown_.throwing.push_back(thrower);
    }
  }
  if (!shown_.glows) {
    shown_.glows.emplace();
  }
  showStatuses(frame);
  for (std::uint32_t passed = 0; passed < frames; ++passed) {
    shown_.glows->tick(shown_.glows->ownRolls());
  }
  for (const coop::BattleThrow& landed : step.landed) {
    const auto figure = std::ranges::find_if(frame.figures, [&](const coop::BattleFigure& shown) {
      return landed.target < shown_.glowBodies.size() &&
             shown.slot == shown_.glowBodies[landed.target].npc.value_or(coop::PartnerFigureSlot);
    });
    if (figure == frame.figures.end()) {
      continue;
    }
    game::battle::Fighter body;
    body.position = {.x = figure->x, .z = figure->z};
    body.combatant.height = shown_.glowBodies[landed.target].height;
    shown_.glows->addItemParticles(landed.target, body);
  }
  scene.parts().battle.battleVisuals.setStatusVisuals(shown_.glows, shown_.glowBodies);
  showFlyingItem(play, step);
}

void GuestBattleScene::showFlyingItem(PlaySession& play, const CoopThrowFollower::Step& step) {
  FieldFeature& scene = play.scene();
  std::vector<FlyingItemSprite> items;
  const session::InventoryAdapter* inventory = play.coopInventory();
  for (const coop::BattleThrow& shown : step.shown) {
    if (inventory == nullptr) {
      break;
    }
    const std::optional<assets::ItemHandle> handle = inventory->items().handleOf(shown.item);
    const std::optional<assets::ItemEntry::Icon> icon =
        handle ? inventory->items().at(*handle).icon() : std::nullopt;
    std::optional<glm::vec3> at;
    if (shown.stage == coop::BattleThrowStage::Flight) {
      at = glm::vec3{static_cast<float>(shown.x), static_cast<float>(shown.height),
                     static_cast<float>(shown.z)};
    } else if (shown.thrower == self()) {
      at = scene.parts().actors.actorPoses.playerNodePoint(GuestThrowHandNode, glm::vec3{0.0F});
    } else {
      at = scene.parts().coop.coopViews.coopPlayerNodePoint(shown.thrower, GuestThrowHandNode,
                                                            glm::vec3{0.0F});
    }
    if (icon && at) {
      items.push_back(
          {.position = *at, .icon = icon->cell, .palette = icon->palette, .key = shown.serial});
    }
  }
  scene.parts().overlays.itemSprites.setFlyingItems(std::move(items));
}

void GuestBattleScene::stepThrowClips(PlaySession& play) {
  FieldFeature& scene = play.scene();
  std::erase_if(shown_.throwing, [&](coop::PlayerId id) {
    if (id == self()) {
      if (!scene.parts().actors.playerSceneClip.playerClipPlayedThrough()) {
        return false;
      }
      scene.parts().actors.playerSceneClip.playPlayerSceneClip(std::nullopt);
      return true;
    }
    if (!scene.parts().coop.coopBodies.coopPlayerClipPlayedThrough(id)) {
      return false;
    }
    static_cast<void>(scene.parts().coop.coopBodies.playCoopPlayerClip(id, std::nullopt));
    return true;
  });
}

void GuestBattleScene::stop(PlaySession& play) {
  FieldFeature& scene = play.scene();
  shown_.effects.stop(scene);
  for (const coop::PlayerId id : std::exchange(shown_.throwing, {})) {
    if (id == self()) {
      scene.parts().actors.playerSceneClip.playPlayerSceneClip(std::nullopt);
    } else {
      static_cast<void>(scene.parts().coop.coopBodies.playCoopPlayerClip(id, std::nullopt));
    }
  }
  scene.parts().overlays.itemSprites.setFlyingItem(std::nullopt);
  scene.parts().battle.battleVisuals.setStatusVisuals(std::nullopt, {});
  shown_.glows.reset();
  shown_.glowBodies.clear();
  shown_.statuses.reset();
  shown_.throws.reset();
  play.useCoopBattleSounds({}, {});
}

// Every guest's camera follows the host's fight, the one it started too: the host's own camera
// stands where the battle began, and the fighters it keeps on that screen can stand away from this
// player's.
void GuestBattleScene::lookAtBattle(PlaySession& play, const coop::BattleFrame& frame,
                                    std::uint32_t frames) {
  const render::MapCamera* camera = play.scene().parts().view.camera.camera();
  const std::optional<glm::vec2> centre = coopFightCentre(frame.figures);
  if (camera == nullptr || !centre) {
    return;
  }
  const float ground = play.scene().field().actors().host().state().position.y;
  const auto point = camera->projectToBackground({centre->x, ground, centre->y});
  if (!point) {
    return;
  }
  const glm::vec2 from =
      shown_.fightCamera.value_or(camera->scroll() + (camera->visibleSize() * 0.5F));
  shown_.fightCamera = coopFollowFight(from, point->pixel, frames);
  play.scene().parts().view.camera.setCameraPixel(shown_.fightCamera);
}

void GuestBattleScene::lookBack(PlaySession& play) {
  if (shown_.fightCamera) {
    play.scene().parts().view.camera.setCameraPixel(std::nullopt);
    shown_.fightCamera.reset();
  }
}

void GuestBattleScene::reset() {
  shown_.frame.reset();
  shown_.fightCamera.reset();
}

} // namespace dwe::app
