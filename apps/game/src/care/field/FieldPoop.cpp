#include "care/field/FieldPoop.hpp"

#include <CoreLog.hpp>
#include <CoreMath.hpp>
#include <Field.hpp>
#include <MapDocument.hpp>
#include <PoopPiles.hpp>
#include <SceneComponents.hpp>

#include <cmath>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"

namespace dwe::app {

namespace {

// A co-op guest's eat waits this long for the host's word, then is dropped (as an item's take).
constexpr float EatWaitSeconds = 10.0F;

// partner_impl.c: createPoopPile: the cloud's x is (tile x - 50) * 100 + 50 and its z
// (50 - tile y) * 100 - 50, the middle of the tile in the original's axes.
constexpr std::int32_t PileTileOrigin = 50;
constexpr std::int32_t PileTileSide = 100;
constexpr std::int32_t PileTileHalf = 50;

glm::vec3 centreOf(game::partner::Tile tile) {
  return assets::collisionCellCenter({.column = tile.x, .row = tile.y});
}

const session::WildPoopRules* wildOf(const session::PoopAdapter& poop) {
  const auto& rules = poop.rules();
  return rules.has_value() && rules->wild.has_value() ? &*rules->wild : nullptr;
}

const session::EatPoopRules* eatOf(const session::PoopAdapter& poop) {
  const auto& rules = poop.rules();
  return rules.has_value() && rules->eat.has_value() ? &*rules->eat : nullptr;
}

} // namespace

FieldPoop::FieldPoop(session::GameSession& session, session::PoopAdapter& poop, FieldFeature& scene)
    : deps_{.session = &session, .poop = &poop, .field = &scene} {}

void FieldPoop::placeOne() {
  const game::field::Field& field = deps_.field->field();
  const game::field::CharacterState partner = field.actors().partner().state();
  const assets::CollisionCell cell = assets::collisionCellAt(partner.position);
  const std::optional<session::PendingPile> pending = deps_.poop->store().nextPending();
  const std::optional<game::partner::Tile> placed = deps_.poop->store().placePending(
      *deps_.session, field.terrain().mapId(), {.x = cell.column, .y = cell.row},
      assets::yawToOriginal(partner.yaw));
  if (placed && pending && coop_.guest) {
    coop_.share.left.push_back(
        {.map = field.terrain().mapId(), .tile = *placed, .size = pending->size});
  }
  if (placed && deps_.care != nullptr) {
    deps_.care->cleanup().noteDropped(*deps_.session, field.terrain().mapId(), *placed);
  }
  if (placed) {
    // partner_impl.c: createPoopPile puffs a cloud over the pile's tile (createCloudFX).
    deps_.field->parts().overlays.fx.fieldEffects().addCloud(
        ((placed->x - PileTileOrigin) * PileTileSide) + PileTileHalf,
        ((PileTileOrigin - placed->y) * PileTileSide) - PileTileHalf);
  }
}

void FieldPoop::update() {
  game::field::Field& field = deps_.field->field();
  if (active() || field.terrain().mapId().empty()) {
    return;
  }
  // A pile left off the field's scenes (handleSleeping, on waking) goes down at once.
  while (deps_.poop->store().nextPending().has_value()) {
    placeOne();
  }
  if (deps_.session->partner().toilet().wildPoopDue()) {
    if (wildOf(*deps_.poop) == nullptr) {
      // Without the scene's rules the pile and its care effects come at once.
      deps_.session->care().leaveWildPile();
      placeOne();
      deps_.session->care().finishWildPoop();
      return;
    }
    // partner.c: tickWildPoop sub state 0: the player stops and looks at the partner, which runs
    // up to it.
    field.stage().holds().holdForCare(true);
    field.actors().care().runUp();
    scene_.step = Step::RunUp;
    core::logDebug("[port:poop] tickWildPoop (partner.c:593): partner state 7");
    return;
  }
  checkEating();
}

void FieldPoop::leavePile() {
  // Sub state 2: createPoopPile and handleWildPoop, the care mistake, mood and weight with it.
  deps_.session->care().leaveWildPile();
  placeOne();
  core::logDebug("[port:poop] tickWildPoop (partner.c:620): createPoopPile, handleWildPoop");
}

void FieldPoop::endScene() {
  // Sub state 3: the player is free again and the tamer level may drop.
  deps_.session->care().finishWildPoop();
  finish();
  core::logDebug("[port:poop] tickWildPoop (partner.c): sub state 3, addTamerLevel");
}

void FieldPoop::checkEating() {
  const session::EatPoopRules* eat = eatOf(*deps_.poop);
  if (eat == nullptr || !deps_.session->partner().toilet().eatsPoop()) {
    return;
  }
  game::field::Field& field = deps_.field->field();
  const glm::vec3 player = field.actors().host().state().position;
  // partner_impl.c: tickPoopDetection: the first pile of the map with the player in its box.
  for (const game::partner::PoopPile& pile : deps_.poop->store().onMap(field.terrain().mapId())) {
    const glm::vec3 centre = centreOf(pile.tile);
    const auto reach = static_cast<float>(eat->reachOf(pile.size));
    if (std::abs(player.x - centre.x) >= reach || std::abs(player.z - centre.z) >= reach) {
      continue;
    }
    scene_.pileTile = pile.tile;
    field.stage().holds().holdForCare(true);
    field.actors().care().walkTo({centre.x, field.actors().partner().state().position.y, centre.z},
                                 scene::Motion::Walk);
    scene_.step = Step::ToPile;
    core::logDebug("[port:poop] tickPoopDetection (partner_impl.c:1688): pile ({}, {}) size {}: "
                   "partner state 9, partnerTickEatShit",
                   pile.tile.x, pile.tile.y, pile.size);
    return;
  }
}

void FieldPoop::finish() {
  deps_.field->parts().actors.partnerSceneClip.playPartnerClip(std::nullopt);
  deps_.field->field().stage().holds().holdForCare(false);
  scene_.step = Step::None;
}

bool FieldPoop::tick(float seconds) {
  if (!active()) {
    return false;
  }
  deps_.field->tick({}, seconds);
  deps_.session->tick(seconds);
  deps_.field->finishTick();
  const game::field::Field& field = deps_.field->field();
  const session::WildPoopRules* wild = wildOf(*deps_.poop);
  const session::EatPoopRules* eat = eatOf(*deps_.poop);
  switch (scene_.step) {
  case Step::RunUp:
    // Sub state 1: close enough, the partner squats.
    if (!field.actors().care().walking()) {
      if (wild == nullptr) {
        leavePile();
        endScene();
        return false;
      }
      deps_.field->parts().actors.partnerSceneClip.playPartnerClip(wild->squatClip);
      scene_.step = Step::Squat;
    }
    return false;
  case Step::Squat:
    // Sub state 2: at the clip's end, the pile and the after clip.
    if (deps_.field->parts().actors.partnerSceneClip.partnerClipFinished()) {
      leavePile();
      if (wild == nullptr) {
        endScene();
        return false;
      }
      deps_.field->parts().actors.partnerSceneClip.playPartnerClip(wild->afterClip);
      scene_.step = Step::After;
    }
    return false;
  case Step::After:
    if (deps_.field->parts().actors.partnerSceneClip.partnerClipFinished()) {
      endScene();
    }
    return false;
  case Step::ToPile:
    // partnerTickEatShit sub state 1: on the pile, the partner eats.
    if (!field.actors().care().walking()) {
      if (eat == nullptr) {
        finish();
        return false;
      }
      deps_.field->parts().actors.partnerSceneClip.playPartnerClip(eat->eatClip);
      scene_.step = Step::Eat;
    }
    return false;
  case Step::Eat:
    // Sub state 3: handleEatingPoop at the clip's end.
    return deps_.field->parts().actors.partnerSceneClip.partnerClipFinished() && eatPile(field);
  case Step::EatAsked:
    return settleEat(seconds);
  case Step::None:
    break;
  }
  return false;
}

bool FieldPoop::eatPile(const game::field::Field& field) {
  if (coop_.guest) {
    coop_.share.eat = {.state = FieldPileShare::Eat::State::Asked,
                       .mapId = field.terrain().mapId(),
                       .tile = scene_.pileTile,
                       .number = 0,
                       .size = 0};
    scene_.eatWait = 0.0F;
    scene_.step = Step::EatAsked;
    return false;
  }
  const std::optional<std::int32_t> size =
      deps_.poop->store().remove(field.terrain().mapId(), scene_.pileTile);
  if (size) {
    deps_.session->care().eatPoop(*size);
    core::logDebug("[port:poop] partnerTickEatShit (partner.c:721): handleEatingPoop, size {}",
                   *size);
  }
  finish();
  return size.has_value();
}

bool FieldPoop::settleEat(float seconds) {
  using State = FieldPileShare::Eat::State;
  FieldPileShare::Eat& eat = coop_.share.eat;
  switch (eat.state) {
  case State::Granted:
    (void)deps_.poop->store().remove(eat.mapId, eat.tile);
    deps_.session->care().eatPoop(eat.size);
    core::logDebug("[port:poop] partnerTickEatShit (partner.c:721): handleEatingPoop, size {}, the "
                   "host's pile",
                   eat.size);
    eat = {};
    finish();
    return true;
  case State::Refused:
    core::logInfo("coop: the pile at ({}, {}) was gone on the host; the partner eats nothing",
                  eat.tile.x, eat.tile.y);
    break;
  case State::None:
  case State::Asked:
  case State::Sent:
    scene_.eatWait += seconds;
    if (scene_.eatWait <= EatWaitSeconds) {
      return false;
    }
    core::logWarning("coop: no answer from the host on eating the pile at ({}, {}); dropped",
                     eat.tile.x, eat.tile.y);
    break;
  }
  eat = {};
  finish();
  return false;
}

void FieldPoop::show() {
  const auto& rules = deps_.poop->rules();
  if (!rules) {
    return;
  }
  const game::field::Field& field = deps_.field->field();
  // renderPoop: each pile at its tile's centre, at the partner's height, scaled by its size.
  const float height = field.actors().partner().state().position.y;
  std::vector<glm::mat4> places;
  for (const game::partner::PoopPile& pile : deps_.poop->store().onMap(field.terrain().mapId())) {
    glm::vec3 centre = centreOf(pile.tile);
    centre.y = height;
    const float scale = static_cast<float>(pile.size) / static_cast<float>(rules->look.modelSize);
    places.push_back(glm::scale(glm::translate(glm::mat4{1.0F}, centre), glm::vec3{scale}));
  }
  deps_.field->parts().maps.props.setProps(rules->look.model, std::move(places));
}

} // namespace dwe::app
