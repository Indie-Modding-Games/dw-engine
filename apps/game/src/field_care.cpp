#include "field_care.hpp"

#include <Carer.hpp>
#include <DigimonTable.hpp>
#include <FieldFeature.hpp>
#include <FieldParts.hpp>
#include <GameSession.hpp>
#include <MapDocument.hpp>
#include <PoopAdapter.hpp>
#include <PoopCareAdapter.hpp>

#include <algorithm>
#include <utility>

namespace dwe::app {

namespace {

// The resident an NPC stands for: its own species, or the resident whose name its row shares (the
// city's NPCs use story copies of the species, like eand for Andromon).
std::optional<std::int32_t> residentOf(const std::vector<std::int32_t>& residents,
                                       const assets::DigimonTable* species, std::int32_t npcType) {
  if (std::ranges::contains(residents, npcType)) {
    return npcType;
  }
  if (species == nullptr) {
    return std::nullopt;
  }
  const auto row = [&](std::int32_t index) {
    const auto found = std::ranges::find(species->digimon, index, &assets::DigimonRow::index);
    return found == species->digimon.end() ? nullptr : &*found;
  };
  const assets::DigimonRow* npc = row(npcType);
  if (npc == nullptr) {
    return std::nullopt;
  }
  const auto same = std::ranges::find_if(residents, [&](std::int32_t resident) {
    const assets::DigimonRow* found = row(resident);
    return found != nullptr && found->name == npc->name;
  });
  return same == residents.end() ? std::nullopt : std::optional{*same};
}

// Recruited residents near the player on the praise maps praise the cleanup.
void meetResidents(FieldFeature& scene, session::GameSession& session,
                   session::PoopCareAdapter& care, const std::vector<std::int32_t>& residents,
                   const assets::DigimonTable* species) {
  const game::carer::CarerRules* rules = care.rules();
  const game::field::Field& field = scene.field();
  if (rules == nullptr || residents.empty() ||
      std::ranges::none_of(rules->praise.maps, [&](const std::string& prefix) {
        return field.terrain().mapId().starts_with(prefix);
      })) {
    return;
  }
  const glm::vec3 player = field.actors().host().state().position;
  for (const game::field::NpcBody& body : field.npcs().roster().bodies()) {
    const assets::MapNpc* record = field.npcs().roster().recordOf(body.scriptId);
    const auto position = field.npcs().roster().positionOf(body.scriptId);
    if (record == nullptr || !position ||
        flatDistance(player, *position) > static_cast<float>(rules->praise.reach)) {
      continue;
    }
    if (const auto resident = residentOf(residents, species, record->typeId)) {
      care.cleanup().meetResident(session, *resident);
    }
  }
}

} // namespace

FieldCare::FieldCare(session::GameSession& session, session::PoopCareAdapter& care,
                     session::PoopAdapter& poop, ui::Ui& ui, game::story::SoundPort* sound)
    : session_(&session), care_(&care), poop_(&poop), pose_(sound), hud_(ui) {}

void FieldCare::enterMap(FieldFeature& scene) {
  if (care_->active()) {
    bins_.block(scene.field());
  }
}

bool FieldCare::tick(FieldFeature& scene, CareKeys keys, double seconds, bool walking) {
  hud_.toasts().tick(seconds);
  if (pose_.tick(scene, seconds)) {
    return keys.confirm;
  }
  settleScoop(scene);
  target_.clear();
  if (!care_->active() || !walking) {
    return false;
  }
  meetResidents(scene, *session_, *care_, residents_, hud_.notices().species());
  hud_.take(*care_);
  const bool kit = care_->gifts().hasKit();
  const bool scoops =
      kit && (share_ == nullptr || share_->scoop.state != FieldPileShare::Eat::State::Sent);
  const CareHands hands{
      .scoops = scoops,
      .bag = {.held = care_->record().bag, .capacity = care_->cleanup().capacity()}};
  target_.find(scene.field(), *poop_, bins_, hands);
  if (kit && target_.prompt().empty()) {
    target_.hint().find(scene.field(), *poop_, bins_, hands.bag);
  }
  const auto act = [&](const CareTarget& target) {
    if (target.pile()) {
      scoop(scene, *target.pile());
      return;
    }
    const game::carer::TrashBin& bin = *target.bin();
    if (care_->cleanup().throwAway(*session_, bin.id) == session::ThrowResult::Thrown) {
      scene.field().actors().host().turnTo(binCentre(bin));
      pose_.playSound();
    }
    hud_.take(*care_);
  };
  if (keys.confirm && target_.takesConfirm(scene.field().triggers().talk().interaction())) {
    act(target_);
    return true;
  }
  if (keys.scoop && !target_.prompt().empty()) {
    act(target_);
  } else if (keys.scoop) {
    CareTarget further;
    further.find(scene.field(), *poop_, bins_, hands, ScoopKeyReach);
    if (!further.prompt().empty()) {
      act(further);
    }
  }
  return false;
}

void FieldCare::scoop(FieldFeature& scene, game::partner::Tile tile) {
  const std::string map = scene.field().terrain().mapId();
  scene.field().actors().host().turnTo(
      assets::collisionCellCenter({.column = tile.x, .row = tile.y}));
  target_.hint().clear();
  if (care_->record().bag >= care_->cleanup().capacity()) {
    hud_.toast({.key = "poop_care.notice.bag_full"});
    return;
  }
  if (share_ != nullptr) {
    share_->scoop = {.state = FieldPileShare::Eat::State::Asked,
                     .mapId = map,
                     .tile = tile,
                     .number = 0,
                     .size = 0};
    pose_.start(scene);
    return;
  }
  if (care_->cleanup().scoop(*session_, map, tile) == session::ScoopResult::Scooped) {
    pose_.start(scene);
    pose_.playSound();
  }
  hud_.take(*care_);
}

void FieldCare::settleScoop(FieldFeature& scene) {
  if (share_ == nullptr) {
    return;
  }
  FieldPileShare::Eat& asked = share_->scoop;
  if (asked.state == FieldPileShare::Eat::State::Granted) {
    if (care_->cleanup().scoop(*session_, asked.mapId, asked.tile, false) ==
        session::ScoopResult::Scooped) {
      pose_.playSound();
    }
    (void)poop_->store().remove(asked.mapId, asked.tile);
    asked = {};
    hud_.take(*care_);
  } else if (asked.state == FieldPileShare::Eat::State::Refused) {
    asked = {};
    hud_.toast({.key = "poop_care.notice.gone"});
  }
  (void)scene;
}

void FieldCare::show(FieldFeature& scene, bool promptsShown) {
  bins_.draw(scene, care_->active());
  if (!promptsShown) {
    hud_.show(*care_, {});
    return;
  }
  target_.place(scene);
  hud_.show(*care_,
            {.prompt = target_.prompt(), .promptAt = target_.at(), .hint = target_.hint().view()});
}

} // namespace dwe::app
