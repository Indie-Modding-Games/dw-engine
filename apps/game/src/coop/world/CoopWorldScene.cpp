#include <CoreLog.hpp>
#include <FieldFeature.hpp>
#include <FieldParts.hpp>

#include <algorithm>
#include <optional>
#include <set>
#include <span>
#include <utility>
#include <vector>

#include "coop/snapshot/CoopSnapshot.hpp"
#include "coop/snapshot/CoopSnapshotInterpolation.hpp"
#include "coop/world/CoopFigures.hpp"
#include "coop/world/CoopWorld.hpp"

// The co-op shared world's side that needs the scene: kept out of coop_world.cpp so its logic
// tests against a bare field.

namespace dwe::app {

namespace coop = game::coop;

namespace {

// The players drawn, and the ones on a map that shares its figures with this one.
void seatRiders(FieldFeature& scene, std::span<const coop::FigureSeat> seats, coop::PlayerId self) {
  std::vector<game::field::FigureRider> riders;
  for (const coop::FigureSeat& seat : seats) {
    if (seat.player != self) {
      riders.push_back({.id = seat.player,
                        .figure = seat.figure,
                        .entity = scene.parts().coop.coopBodies.coopPlayerEntity(seat.player)});
    }
  }
  scene.field().stage().riders().set(std::move(riders));
}

} // namespace

void applyCoopMove(FieldFeature& scene, CoopGuestWorld& guest, bool ownDeath) {
  if (auto move =
          guest.apply(scene.field(), scene.parts().coop.coopViews.movingCoopSelf() || ownDeath)) {
    scene.parts().coop.coopViews.moveCoopSelf(move->map, move->exit, move->at, move->reload,
                                              move->beside);
  }
}

void presentCoopPlayers(FieldFeature& scene, const PresentedCoopWorld* world,
                        const CoopGuestWorld& guest, std::string_view hostPartner,
                        std::span<const coop::PlayerId> fighting) {
  const game::field::Field& field = scene.field();
  // Positions of another map are never drawn on this one (#356).
  const bool sameMap = world != nullptr && world->mapId == field.terrain().mapId() &&
                       !field.transition().mapChangePending() &&
                       !scene.parts().coop.coopViews.movingCoopSelf();
  std::set<coop::PlayerId> shown;
  if (sameMap) {
    const auto entityOf = [&](coop::PlayerId owner,
                              coop::EntityRole role) -> const PresentedCoopEntity* {
      const auto found = std::ranges::find_if(world->entities, [&](const auto& entity) {
        return entity.owner == owner && entity.role == role;
      });
      return found != world->entities.end() ? &*found : nullptr;
    };
    const auto stateOf = [&](coop::PlayerId owner,
                             coop::EntityRole role) -> std::optional<game::field::CharacterState> {
      const PresentedCoopEntity* found = entityOf(owner, role);
      if (found == nullptr) {
        return std::nullopt;
      }
      return game::field::CharacterState{.position = found->position,
                                         .yaw = found->yaw,
                                         .motion = sceneMotionOf(found->motion),
                                         .placements = found->teleports};
    };
    const auto clipOf = [&](coop::PlayerId owner,
                            coop::EntityRole role) -> std::optional<game::field::PlayedClip> {
      const PresentedCoopEntity* found = entityOf(owner, role);
      return found != nullptr ? playedClipOf(found->action) : std::nullopt;
    };
    for (const PresentedCoopEntity& entity : world->entities) {
      const coop::PlayerId owner = entity.owner;
      if (entity.role != coop::EntityRole::Player || owner == guest.self() ||
          !guest.session().inSession(owner) || shown.contains(owner)) {
        continue;
      }
      std::string partner = guest.session().partnerOf(owner);
      if (partner.empty() && owner == coop::HostPlayerId) {
        partner = std::string{hostPartner};
      }
      if (auto presented = scene.parts().coop.coopBodies.presentCoopPlayer(
              owner, stateOf(owner, coop::EntityRole::Player),
              stateOf(owner, coop::EntityRole::Partner), partner,
              clipOf(owner, coop::EntityRole::Player), clipOf(owner, coop::EntityRole::Partner));
          !presented) {
        core::logWarning("coop: could not present player {}: {}", owner, presented.error().message);
      }
      shown.insert(owner);
    }
  }
  for (const coop::PlayerId id : scene.parts().coop.coopViews.coopPlayers()) {
    if (shown.contains(id)) {
      continue;
    }
    if (guest.session().inSession(id)) {
      (void)scene.parts().coop.coopBodies.presentCoopPlayer(id, std::nullopt);
    } else if (!guest.session().keepsBodies(id, fighting)) {
      scene.parts().coop.coopBodies.removeCoopPlayer(id);
    }
  }
  seatRiders(scene,
             sameMap ? std::span<const coop::FigureSeat>{world->riders}
                     : std::span<const coop::FigureSeat>{},
             guest.self());
}

void applyCoopMapEdits(FieldFeature& scene, const CoopWorldShare& share) {
  for (const coop::WorldEdit& edit : share.mapEdits) {
    if (edit.kind == coop::WorldEditKind::MapObject) {
      scene.parts().maps.mapObjectModels.setMapObjectFlag(edit.key, edit.value);
    } else if (edit.kind == coop::WorldEditKind::MapBlock) {
      scene.parts().maps.mapObjectModels.blockCells({.column = edit.key, .row = edit.value},
                                                    edit.width, edit.height);
    } else if (isCoopFigureEdit(edit)) {
      applyCoopFigureEdit(scene.field().stage().figures(), edit, share.arriving);
    }
  }
}

} // namespace dwe::app
