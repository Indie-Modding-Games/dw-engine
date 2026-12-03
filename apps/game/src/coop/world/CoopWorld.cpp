#include "coop/world/CoopWorld.hpp"

#include <dwe/core/log.hpp>
#include <dwe/game/field/grid.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

#include "coop/roam/CoopRoam.hpp"
#include "coop/snapshot/CoopSnapshot.hpp"

namespace dwe::app {

namespace {

namespace coop = game::coop;

// How often a guest reports its transform: every third 60 Hz tick, as the host's snapshots.
constexpr std::uint64_t ReportTicks = 3;
// The guest's ticks per second: its states' sequence counts them.
constexpr std::int64_t GuestTicksPerSecond = 60;
// Gym equipment is a few cells away; a held partner reported farther from its player is not drawn.
constexpr float HeldPartnerReach = 2000.0F;

std::uint16_t yawUnitsOf(float yaw) {
  constexpr double Tau = std::numbers::pi_v<double> * 2.0;
  double turn = std::fmod(static_cast<double>(yaw), Tau);
  if (turn < 0.0) {
    turn += Tau;
  }
  return static_cast<std::uint16_t>(std::lround(turn * 65536.0 / Tau) & 0xFFFF);
}

coop::Motion coopMotionOf(scene::Motion motion) {
  switch (motion) {
  case scene::Motion::Idle:
    return coop::Motion::Idle;
  case scene::Motion::Walk:
    return coop::Motion::Walk;
  case scene::Motion::Run:
    return coop::Motion::Run;
  }
  return coop::Motion::Idle;
}

std::int32_t clampedCoordinate(float value) {
  const float bounded =
      std::clamp(std::isfinite(value) ? value : 0.0F, -static_cast<float>(coop::MaxWorldCoordinate),
                 static_cast<float>(coop::MaxWorldCoordinate));
  return static_cast<std::int32_t>(std::lround(bounded));
}

} // namespace

coop::PlayerPose coopPoseOf(std::string mapId, const game::field::CharacterState& state) {
  return {.mapId = std::move(mapId),
          .x = clampedCoordinate(state.position.x),
          .y = clampedCoordinate(state.position.y),
          .z = clampedCoordinate(state.position.z),
          .yaw = yawUnitsOf(state.yaw),
          .motion = coopMotionOf(state.motion),
          .teleports = static_cast<std::uint8_t>(state.placements % coop::TeleportWrap)};
}

scene::Motion sceneMotionOf(coop::Motion motion) {
  switch (motion) {
  case coop::Motion::Idle:
    return scene::Motion::Idle;
  case coop::Motion::Walk:
    return scene::Motion::Walk;
  case coop::Motion::Run:
    return scene::Motion::Run;
  }
  return scene::Motion::Idle;
}

assets::SpawnPoint coopSpawnOf(const coop::PlayerPose& pose) {
  return {.position = {static_cast<float>(pose.x), static_cast<float>(pose.y),
                       static_cast<float>(pose.z)},
          .yaw = static_cast<float>(pose.yaw) * (std::numbers::pi_v<float> * 2.0F) / 65536.0F};
}

game::field::CharacterState fieldStateOf(const coop::TrackedPose& pose) {
  return {.position = {pose.x, pose.y, pose.z},
          .yaw = pose.yaw,
          .motion = sceneMotionOf(pose.motion),
          .placements = pose.teleports};
}

CoopHostWorld::CoopHostWorld(std::string hostName, std::string hostPartner)
    : authority_{std::move(hostName), std::move(hostPartner)} {}

std::optional<coop::PlayerId> CoopHostWorld::join(std::string name, std::string partner,
                                                  net::Millis now,
                                                  std::optional<coop::PlayerId> as) {
  const auto id = authority_.join(std::move(name), std::move(partner), now, as);
  if (id) {
    core::logInfo("coop: player {} joined the session ({} players)", *id, authority_.size());
    if (const auto seat = seats_.find(*id); seat != seats_.end()) {
      returning_.insert_or_assign(*id, std::move(seat->second));
      seats_.erase(seat);
    }
  }
  return id;
}

void CoopHostWorld::keepSeats(std::span<const coop::PlayerId> held) {
  std::erase_if(seats_, [&](const auto& seat) { return !std::ranges::contains(held, seat.first); });
}

void CoopHostWorld::leave(coop::PlayerId id) {
  if (const coop::PlayerRecord* record = authority_.find(id);
      record != nullptr && id != coop::HostPlayerId && authority_.roam() == coop::CoopRoam::Free &&
      record->pose && record->pose->mapId != authority_.worldMap()) {
    seats_.insert_or_assign(id, *record->pose);
  } else {
    seats_.erase(id);
  }
  returning_.erase(id);
  movedEpoch_.erase(id);
  std::erase_if(travels_, [id](const auto& travel) { return travel.first == id; });
  if (authority_.leave(id)) {
    core::logInfo("coop: player {} left the session ({} players)", id, authority_.size());
  }
  forgetTracks(id);
  placed_.erase(id);
  verdicts_.erase(id);
  whereabouts_.erase(id);
  heardPace_.erase(id);
  states_.erase(id);
  sharing_.erase(id);
  editsSentFor_.erase(id);
  groundSentFor_.erase(id);
  roamMaps_.leave(id);
  ledger_.leave(id);
  synced_.erase(id);
  std::erase_if(asks_, [id](const auto& ask) { return ask.first == id; });
  std::erase_if(claims_, [id](const auto& claim) { return claim.first == id; });
  lastClaim_.erase(id);
}

void CoopHostWorld::setPartner(coop::PlayerId id, std::string species) {
  if (const coop::PlayerRecord* record = authority_.find(id);
      record != nullptr && record->partnerSpecies != species) {
    core::logInfo("coop: player {}'s partner is now {}", id, species);
    authority_.setPartner(id, std::move(species));
  }
}

void CoopHostWorld::receive(coop::PlayerId from, const coop::Message& message, net::Millis now) {
  if (const auto* form = std::get_if<coop::PartnerForm>(&message)) {
    // The link's player's own partner, whatever player the message names.
    setPartner(from, form->species);
    return;
  }
  if (const auto* ask = std::get_if<coop::WorldAsk>(&message)) {
    // Taken after the host's next tick (share), against its own world.
    asks_.emplace_back(from, *ask);
    return;
  }
  if (const auto* claim = std::get_if<coop::ItemClaim>(&message)) {
    claims_.emplace_back(from, *claim);
    return;
  }
  if (const auto* pile = std::get_if<coop::PileAsk>(&message)) {
    pileAsks_.emplace_back(from, *pile);
    return;
  }
  if (const auto* travel = std::get_if<coop::TravelAsk>(&message)) {
    travels_.emplace_back(from, *travel);
    return;
  }
  if (std::holds_alternative<coop::LeadNpcs>(message) ||
      std::holds_alternative<coop::NpcsGone>(message) ||
      std::holds_alternative<coop::GroundItems>(message)) {
    // A battle's stage hides the others (away), yet its player stays on its map.
    const auto where = whereabouts_.find(from);
    if (authority_.roam() == coop::CoopRoam::Free && where != whereabouts_.end() &&
        (!where->second.away || std::holds_alternative<coop::NpcsGone>(message))) {
      roamMaps_.receive(from, where->second.mapId, message, now);
    }
    return;
  }
  if (const auto* battle = std::get_if<coop::LeadBattle>(&message)) {
    if (authority_.roam() == coop::CoopRoam::Free && coop::validGuest(from) &&
        battle->peer != from && authority_.find(from) != nullptr &&
        authority_.find(battle->peer) != nullptr) {
      leadBattles_.push_back(
          {.to = battle->peer,
           .message = coop::LeadBattle{.peer = from, .message = battle->message}});
    }
    return;
  }
  const auto* state = std::get_if<coop::PlayerState>(&message);
  if (state == nullptr) {
    return;
  }
  if (state->player == from && authority_.find(from) != nullptr) {
    heardPace_[from] = paces_;
    // Moved by the host to another map: what it reports from the old one says nothing of where.
    const auto moved = movedEpoch_.find(from);
    const bool stale = moved != movedEpoch_.end() && moved->second != state->epoch;
    if (moved != movedEpoch_.end() && !stale) {
      movedEpoch_.erase(moved);
    }
    if (const auto known = whereabouts_.find(from);
        !stale && (known == whereabouts_.end() ||
                   static_cast<std::int32_t>(state->sequence - known->second.sequence) > 0)) {
      whereabouts_[from] = {.sequence = state->sequence,
                            .mapId = state->mapId,
                            .away = state->away,
                            .fighting = state->fighting};
      if (state->away) {
        states_[from] = *state;
      }
    }
    if (state->away) {
      authority_.heard(from, now);
      return;
    }
  }
  const coop::StateVerdict verdict = authority_.accept(from, *state, now);
  const auto last = verdicts_.find(from);
  if (verdict != coop::StateVerdict::Accepted &&
      (last == verdicts_.end() || last->second != verdict)) {
    // Once per run of the same verdict: a lagging guest refuses many in a row.
    core::logDebug("coop: player {}'s state {} refused: {}", from, state->sequence,
                   coop::stateVerdictName(verdict));
  }
  verdicts_[from] = verdict;
  if (verdict != coop::StateVerdict::Accepted) {
    return;
  }
  const net::Millis sentAt{static_cast<std::int64_t>(state->sequence) * 1000 / GuestTicksPerSecond};
  (void)tracks_[from].push(state->sequence, sentAt, *authority_.find(from)->pose, now);
  if (state->partner) {
    const coop::HeldPartner& partner = *state->partner;
    (void)partnerTracks_[from].push(state->sequence, sentAt,
                                    {.mapId = state->mapId,
                                     .x = partner.x,
                                     .y = partner.y,
                                     .z = partner.z,
                                     .yaw = partner.yaw,
                                     .motion = partner.motion},
                                    now);
  }
  held_[from] = {.action = state->action, .partner = state->partner};
  states_[from] = *state;
}

void CoopHostWorld::takeOverNpcs(game::field::Field& field) {
  if (!arrival_ || field.mapChangePending()) {
    return;
  }
  game::field::FieldNpcs& npcs = field.npcs();
  if (arrival_->ticks == 0 && !arrival_->handOver.gone.empty()) {
    std::vector<std::size_t> gone(arrival_->handOver.gone.begin(), arrival_->handOver.gone.end());
    npcs.keepOffUntilReload(gone);
  }
  for (const game::field::NpcPose& pose : npcs.poses()) {
    const auto seen = std::ranges::find(
        arrival_->handOver.npcs, static_cast<std::uint16_t>(coop::NpcNetworkBase + pose.slot),
        &coop::EntityState::networkId);
    if (seen == arrival_->handOver.npcs.end() || !arrival_->placed.insert(pose.slot).second) {
      continue;
    }
    if (npcs.mirror(
            {.slot = pose.slot,
             .position = {static_cast<float>(seen->x), static_cast<float>(seen->y),
                          static_cast<float>(seen->z)},
             .yaw = static_cast<float>(seen->yaw) * (std::numbers::pi_v<float> * 2.0F) / 65536.0F,
             .motion = sceneMotionOf(seen->motion)})) {
      static_cast<void>(npcs.releaseMirror(pose.slot));
    }
  }
  if (++arrival_->ticks >= ArrivalTicks ||
      arrival_->placed.size() >= arrival_->handOver.npcs.size()) {
    arrival_.reset();
  }
}

std::vector<CoopOutgoing> CoopHostWorld::mapPlayers(net::Millis now) {
  if (authority_.roam() != coop::CoopRoam::Free) {
    return {};
  }
  const std::string& hostMap = authority_.worldMap();
  ++paces_;
  std::vector<CoopRoamMaps::Guest> guests;
  for (const auto& [id, where] : whereabouts_) {
    const coop::PlayerRecord* record = authority_.find(id);
    if (record != nullptr) {
      const auto pace = heardPace_.find(id);
      const bool missed = pace == heardPace_.end() || paces_ - pace->second > LeadQuietPaces;
      guests.push_back({.id = id,
                        .mapId = where.mapId,
                        .fighting = where.fighting,
                        .heard = now - record->heardAt <= LeadQuiet || !missed});
    }
  }
  if (roamMaps_.update(guests, hostMap, now)) {
    for (const CoopRoamMaps::Guest& guest : guests) {
      if (roamMaps_.leads(guest.id)) {
        core::logInfo("coop: player {} leads {}", guest.id, guest.mapId);
      }
    }
  }
  for (const coop::PlayerRecord& record : authority_.players()) {
    authority_.setLead(record.id, roamMaps_.leads(record.id));
  }
  std::vector<CoopOutgoing> out = roamMaps_.takeNpcRelays();
  for (const auto& [id, where] : whereabouts_) {
    coop::MapPlayers list{.mapId = where.mapId, .players = {}};
    if (!where.mapId.empty() && where.mapId != hostMap) {
      for (const auto& [other, there] : whereabouts_) {
        const auto state = states_.find(other);
        const coop::PlayerRecord* record = authority_.find(other);
        if (other != id && there.mapId == where.mapId && state != states_.end() &&
            state->second.mapId == where.mapId && record != nullptr &&
            now - record->heardAt <= MapPlayersQuiet) {
          list.players.push_back(state->second);
        }
      }
    }
    if (!list.players.empty()) {
      sharing_.insert(id);
    } else if (sharing_.erase(id) == 0 || where.mapId.empty()) {
      continue;
    }
    out.push_back({.to = id, .message = std::move(list)});
  }
  return out;
}

std::vector<coop::PlayerId> CoopHostWorld::away(std::string_view mapId) const {
  std::vector<coop::PlayerId> gone;
  for (const auto& [id, where] : whereabouts_) {
    if (where.away || where.mapId != mapId) {
      gone.push_back(id);
    }
  }
  return gone;
}

bool CoopHostWorld::bodyWanted(coop::PlayerId id, std::string_view mapId) const {
  if (authority_.roam() == coop::CoopRoam::Together) {
    return true;
  }
  const auto where = whereabouts_.find(id);
  return where == whereabouts_.end() || where->second.mapId == mapId;
}

std::vector<coop::PlayerId> CoopHostWorld::playersOn(std::string_view mapId) const {
  std::vector<coop::PlayerId> here = authority_.playersOn(mapId);
  std::erase_if(here, [&](coop::PlayerId id) {
    const auto where = whereabouts_.find(id);
    return where != whereabouts_.end() && where->second.mapId != mapId;
  });
  return here;
}

std::optional<game::field::CharacterState>
CoopHostWorld::partnerAt(coop::PlayerId id, std::string_view mapId, net::Millis now) const {
  const auto held = held_.find(id);
  const auto track = partnerTracks_.find(id);
  if (held == held_.end() || !held->second.partner || track == partnerTracks_.end() ||
      track->second.mapId() != mapId) {
    return std::nullopt;
  }
  const auto pose = track->second.sample(now);
  return pose ? std::optional{fieldStateOf(*pose)} : std::nullopt;
}

void CoopHostWorld::forgetTracks(coop::PlayerId id) {
  tracks_.erase(id);
  partnerTracks_.erase(id);
  held_.erase(id);
}

std::optional<coop::PlayerCorrection> CoopHostWorld::moveTo(coop::PlayerId id,
                                                            const coop::PlayerPose& pose) {
  auto correction = authority_.relocate(id, pose);
  if (!correction) {
    return std::nullopt;
  }
  Whereabouts& where = whereabouts_[id];
  where.mapId = pose.mapId;
  where.away = false;
  where.fighting = false;
  movedEpoch_[id] = correction->epoch;
  states_.erase(id);
  forgetTracks(id);
  placed_.insert(id);
  return correction;
}

std::optional<coop::PlayerCorrection> CoopHostWorld::travel(coop::PlayerId from,
                                                            coop::PlayerId to) {
  const auto where = whereabouts_.find(from);
  const coop::PlayerRecord* target = authority_.find(to);
  if (authority_.roam() != coop::CoopRoam::Free || from == to || !coop::validGuest(from) ||
      authority_.find(from) == nullptr || where == whereabouts_.end() || where->second.away ||
      where->second.fighting || movedEpoch_.contains(from) || target == nullptr || !target->pose) {
    return std::nullopt;
  }
  if (!coopTravelOpen(groupMap_, authority_.roster(), to, where->second.mapId)) {
    return std::nullopt;
  }
  core::logInfo("coop: player {} goes to player {} on {}", from, to, target->pose->mapId);
  return moveTo(from, *target->pose);
}

std::vector<CoopOutgoing> CoopHostWorld::tick(game::field::Field& field, std::uint32_t mapSerial,
                                              std::optional<std::int32_t> arrivalExit,
                                              net::Millis now) {
  std::vector<CoopOutgoing> out;
  const std::string& mapId = field.mapId();
  if (mapId.empty()) {
    return out;
  }
  authority_.setWorldMap(mapId);
  authority_.setHostPose(coopPoseOf(mapId, field.player()), now);
  if (mapSerial_ != mapSerial) {
    // A new map: the field put every guest near the host (Field::placeOtherPlayersNearHost); each
    // one is told so, with the exit the host came in by. In free roam only a reload of the same
    // map does, for the guests on it.
    const bool reload = mapSerial_ && mapOfSerial_ == mapId;
    mapSerial_ = mapSerial;
    mapOfSerial_ = mapId;
    if (authority_.roam() == coop::CoopRoam::Together) {
      placed_.clear();
    } else if (reload) {
      std::erase_if(placed_, [&](coop::PlayerId id) { return bodyWanted(id, mapId); });
    }
    arrival_.reset();
    if (auto handOver = authority_.roam() == coop::CoopRoam::Free && !reload
                            ? roamMaps_.handOver(mapId, now)
                            : std::nullopt) {
      core::logInfo("coop: the host takes {} over from its lead: {} NPCs where they stand, {} gone",
                    mapId, handOver->npcs.size(), handOver->gone.size());
      arrival_ = Arrival{.handOver = std::move(*handOver), .placed = {}, .ticks = 0};
    }
  }
  takeOverNpcs(field);
  out.insert(out.end(), std::make_move_iterator(leadBattles_.begin()),
             std::make_move_iterator(leadBattles_.end()));
  leadBattles_.clear();
  for (const auto& [from, ask] : std::exchange(travels_, {})) {
    if (auto correction = travel(from, ask.to)) {
      out.push_back({.to = from, .message = std::move(*correction)});
    } else {
      core::logInfo("coop: player {} may not go to player {} now", from, ask.to);
    }
  }
  const float radius = field.rules().player.radius;
  for (const coop::PlayerRecord& record : authority_.players()) {
    const coop::PlayerId id = record.id;
    if (id == coop::HostPlayerId) {
      continue;
    }
    if (const auto seat = returning_.find(id); seat != returning_.end()) {
      // Back to its seat: on the map it left from, unless that is the host's or a group map.
      const coop::PlayerPose place = std::move(seat->second);
      returning_.erase(seat);
      if (place.mapId != mapId && !(groupMap_ && groupMap_(place.mapId))) {
        if (auto correction = moveTo(id, place)) {
          core::logInfo("coop: player {} is back on {}, where it left", id, place.mapId);
          out.push_back({.to = id, .message = std::move(*correction)});
          continue;
        }
      }
    }
    const auto body = field.player(id);
    if (!body) {
      if (auto correction = placed_.contains(id) ? authority_.correctionDue(id) : std::nullopt) {
        out.push_back({.to = id, .message = std::move(*correction)});
      }
      continue;
    }
    if (!placed_.contains(id)) {
      // Joined or the group changed map: the guest stands where the host's field put its body.
      if (auto correction = authority_.relocate(id, coopPoseOf(mapId, *body), arrivalExit)) {
        out.push_back({.to = id, .message = std::move(*correction)});
      }
      forgetTracks(id);
      showHeld(field, id, {});
      (void)field.drivePlayer(id, std::nullopt);
      placed_.insert(id);
      continue;
    }
    if (auto correction = authority_.correctionDue(id)) {
      // Refused too often: back to its newest valid pose, on both sides.
      core::logInfo("coop: player {} corrected to its last valid place ({}, {})", id, correction->x,
                    correction->z);
      game::field::CharacterState back = *body;
      back.position = {static_cast<float>(correction->x), static_cast<float>(correction->y),
                       static_cast<float>(correction->z)};
      back.motion = scene::Motion::Idle;
      forgetTracks(id);
      showHeld(field, id, {});
      (void)field.drivePlayer(id, back);
      out.push_back({.to = id, .message = std::move(*correction)});
      continue;
    }
    const auto track = tracks_.find(id);
    if (track == tracks_.end() || track->second.mapId() != mapId) {
      continue;
    }
    const auto held = held_.find(id);
    showHeld(field, id, held != held_.end() ? held->second : OwnerHeld{},
             partnerAt(id, mapId, now));
    if (const auto pose = track->second.sample(now)) {
      const game::field::CharacterState driven = fieldStateOf(*pose);
      // The host's map is the judge of where a body can stand: a pose in a wall is not taken.
      if (game::field::fitsOnGrid(field.collision(), driven.position, radius)) {
        (void)field.drivePlayer(id, driven);
      }
    }
  }
  for (const coop::PlayerRecord& record : authority_.players()) {
    const auto where = whereabouts_.find(record.id);
    authority_.setFighting(record.id, std::ranges::contains(battle_, record.id) ||
                                          (where != whereabouts_.end() && where->second.fighting));
  }
  if (authority_.revision() != rosterSent_) {
    rosterSent_ = authority_.revision();
    const coop::Roster roster = authority_.roster();
    for (const coop::PlayerRecord& record : authority_.players()) {
      if (record.id != coop::HostPlayerId) {
        out.push_back({.to = record.id, .message = roster});
      }
    }
  }
  return out;
}

void CoopHostWorld::showHeld(game::field::Field& field, coop::PlayerId id, const OwnerHeld& held,
                             std::optional<game::field::CharacterState> partnerPose) {
  if (const auto player = field.playerEntity(id)) {
    field.showOwnerClip(*player, playedClipOf(held.action));
  }
  const auto partner = field.partnerEntity(id);
  if (!partner) {
    return;
  }
  std::optional<game::field::CharacterState> at;
  if (held.partner && partnerPose) {
    const auto body = field.player(id);
    if (body && glm::distance(body->position, partnerPose->position) <= HeldPartnerReach) {
      at = partnerPose;
    }
  }
  (void)field.drivePartner(id, at);
  field.showOwnerClip(*partner, at ? playedClipOf(held.partner->action) : std::nullopt);
}

void CoopGuestWorld::receive(const coop::Message& message) {
  if (const auto* correction = std::get_if<coop::PlayerCorrection>(&message)) {
    if (correction->player == self_) {
      pending_ = *correction;
      pendingBeside_ = goingTo_ == correction->mapId;
      goingTo_.reset();
    }
  } else if (const auto* roster = std::get_if<coop::Roster>(&message)) {
    if (!roster_ || coop::sequenceNewer(roster->revision, roster_->revision)) {
      roster_ = *roster;
    }
  } else if (const auto* ground = std::get_if<coop::GroundItems>(&message)) {
    ground_.receive(*ground);
  } else if (const auto* answer = std::get_if<coop::ClaimAnswer>(&message)) {
    answers_.push_back(*answer);
  } else if (const auto* piles = std::get_if<coop::PoopPiles>(&message)) {
    pilesIn_.push_back(*piles);
  } else if (const auto* pileAnswer = std::get_if<coop::PileAnswer>(&message)) {
    pileAnswers_.push_back(*pileAnswer);
  } else if (const auto* taken = std::get_if<coop::GroundTaken>(&message)) {
    groundTaken_.push_back(*taken);
  } else if (const auto* gone = std::get_if<coop::NpcsGone>(&message)) {
    goneIn_.push_back(*gone);
  } else if (const auto* battle = std::get_if<coop::LeadBattle>(&message)) {
    leadBattles_.push_back(*battle);
  } else if (std::holds_alternative<coop::WorldChange>(message) ||
             std::holds_alternative<coop::WorldSync>(message) ||
             std::holds_alternative<coop::MapEdits>(message)) {
    worldIn_.push_back(message);
  }
}

std::optional<CoopGuestWorld::Move> CoopGuestWorld::apply(const game::field::Field& field,
                                                          bool moving) {
  if (!pending_) {
    return std::nullopt;
  }
  const coop::PlayerCorrection& correction = *pending_;
  Move move{.map = correction.mapId,
            .exit = correction.exit,
            .at = {.position = {static_cast<float>(correction.x), static_cast<float>(correction.y),
                                static_cast<float>(correction.z)},
                   .yaw = static_cast<float>(correction.yaw) * (std::numbers::pi_v<float> * 2.0F) /
                          65536.0F},
            .beside = pendingBeside_};
  if (field.mapChangePending() || moving) {
    // On its way (the host's move, or one of the guest's own story): wait for the arrival.
    return std::nullopt;
  }
  if (!asked_ && correction.exit && epoch_ != 0 && placedOn_ == correction.mapId &&
      field.mapId() == correction.mapId) {
    core::logInfo("coop: the host loaded {} again: this game loads it again too", correction.mapId);
    asked_ = true;
    zoneLead_.reset();
    move.reload = true;
    return move;
  }
  if (field.mapId() == correction.mapId &&
      (asked_ || glm::distance(field.player().position, move.at.position) <= 1.0F)) {
    // Arrived (or already there): from now on the reports carry this correction's epoch.
    core::logInfo("coop: placed by the host on {} at ({}, {}), epoch {}", correction.mapId,
                  correction.x, correction.z, correction.epoch);
    epoch_ = correction.epoch;
    placedOn_ = correction.mapId;
    pending_.reset();
    pendingBeside_ = false;
    asked_ = false;
    zoneLead_.reset();
    if (!move.beside && field.mapId() == move.map &&
        glm::distance(field.player().position, move.at.position) > 1.0F) {
      return move;
    }
    return std::nullopt;
  }
  if (!asked_ && epoch_ != 0 && placedOn_ != correction.mapId &&
      field.mapId() != correction.mapId) {
    if (!zoneLead_) {
      zoneLead_ = ZoneLeadTicks;
      zoneChange_ = ZoneChange{.map = correction.mapId, .epoch = correction.epoch};
    }
    if (*zoneLead_ > 0) {
      --*zoneLead_;
      return std::nullopt;
    }
  }
  // Not there yet: ask for it (again, when a story warp of the guest's own took it elsewhere).
  zoneLead_.reset();
  asked_ = true;
  if (field.mapId() != correction.mapId) {
    core::logInfo("coop: the host leads to {}", correction.mapId);
  }
  return move;
}

std::optional<coop::PlayerState> CoopGuestWorld::report(const game::field::Field& field,
                                                        bool moving, std::uint64_t tick, bool away,
                                                        const CoopSceneClips& own) const {
  if (tick % ReportTicks != 0 || pending_ || epoch_ == 0 || field.mapId().empty()) {
    return std::nullopt;
  }
  if (away) {
    return coop::PlayerState{.player = self_,
                             .sequence = static_cast<std::uint32_t>(tick),
                             .epoch = epoch_,
                             .mapId = field.mapId(),
                             .away = true,
                             .fighting = fighting_};
  }
  if (field.mapChangePending() || moving) {
    return std::nullopt;
  }
  const coop::PlayerPose pose = coopPoseOf(field.mapId(), field.player());
  // The host draws the partner where this game has it, not on its own drifting follow.
  const coop::PlayerPose at = coopPoseOf(field.mapId(), field.partner());
  const coop::HeldPartner partner{
      .x = at.x,
      .y = at.y,
      .z = at.z,
      .yaw = at.yaw,
      .motion = at.motion,
      .action = coopActionOf(field.scriptedClipOf(field.partnerEntity()), own.partner)};
  return coop::PlayerState{.player = self_,
                           .sequence = static_cast<std::uint32_t>(tick),
                           .epoch = epoch_,
                           .mapId = pose.mapId,
                           .x = pose.x,
                           .y = pose.y,
                           .z = pose.z,
                           .yaw = pose.yaw,
                           .motion = pose.motion,
                           .action =
                               coopActionOf(field.scriptedClipOf(field.playerEntity()), own.player),
                           .teleports = pose.teleports,
                           .partner = partner,
                           .fighting = fighting_};
}

std::optional<coop::PartnerForm> CoopGuestWorld::partnerForm(std::string_view species,
                                                             std::uint64_t tick) {
  constexpr std::uint64_t ResendTicks = 60;
  if (!roster_ || species.empty() || partnerOf(self_) == species) {
    return std::nullopt;
  }
  if (formSent_ == species && formSentAt_ && tick - *formSentAt_ < ResendTicks) {
    return std::nullopt;
  }
  formSent_ = std::string{species};
  formSentAt_ = tick;
  return coop::PartnerForm{.player = self_, .species = formSent_};
}

bool coopPlayerHere(const game::field::Field& field, std::span<const coop::PlayerId> here,
                    coop::PlayerId player) {
  return !field.mapId().empty() && !field.mapChangePending() &&
         std::ranges::find(here, player) != here.end();
}

bool CoopGuestWorld::leads(std::string_view mapId) const {
  if (!roster_ || mapId.empty()) {
    return false;
  }
  const auto self = std::ranges::find(roster_->players, self_, &coop::RosterEntry::id);
  return self != roster_->players.end() && self->lead && self->mapId == mapId;
}

bool CoopGuestWorld::sharesMap(std::string_view mapId) const {
  return roster_ && std::ranges::any_of(roster_->players, [&](const coop::RosterEntry& entry) {
           return entry.id != self_ && entry.mapId == mapId;
         });
}

std::optional<coop::PlayerId> CoopGuestWorld::leadOf(std::string_view mapId) const {
  if (!roster_ || mapId.empty()) {
    return std::nullopt;
  }
  const auto lead = std::ranges::find_if(roster_->players, [&](const coop::RosterEntry& entry) {
    return entry.lead && entry.mapId == mapId && coop::validGuest(entry.id);
  });
  return lead != roster_->players.end() ? std::optional{lead->id} : std::nullopt;
}

std::vector<coop::PlayerId> CoopGuestWorld::playersOn(std::string_view mapId) const {
  std::vector<coop::PlayerId> players;
  if (roster_ && !mapId.empty()) {
    for (const coop::RosterEntry& entry : roster_->players) {
      if (entry.mapId == mapId) {
        players.push_back(entry.id);
      }
    }
  }
  return players;
}

std::vector<coop::PlayerId> CoopGuestWorld::otherGuests() const {
  std::vector<coop::PlayerId> guests;
  if (roster_) {
    for (const coop::RosterEntry& entry : roster_->players) {
      if (entry.id != self_ && coop::validGuest(entry.id)) {
        guests.push_back(entry.id);
      }
    }
  }
  return guests;
}

bool CoopGuestWorld::hostOn(std::string_view mapId) const {
  if (!roster_) {
    return true;
  }
  const auto host = std::ranges::find(roster_->players, coop::HostPlayerId, &coop::RosterEntry::id);
  return host == roster_->players.end() || host->mapId == mapId;
}

std::optional<coop::LeadNpcs> CoopGuestWorld::leadNpcs(const game::field::Field& field,
                                                       std::uint64_t tick) {
  const std::string& mapId = field.mapId();
  if (tick % (sharesMap(mapId) ? LeadTicks : LeadAloneTicks) != 0 || field.mapChangePending() ||
      !leads(mapId)) {
    return std::nullopt;
  }
  return makeCoopLeadNpcs(field, mapId, self_, ++leadTick_);
}

bool CoopGuestWorld::inSession(coop::PlayerId id) const {
  return !roster_ ||
         std::ranges::any_of(roster_->players, [id](const auto& entry) { return entry.id == id; });
}

std::string CoopGuestWorld::partnerOf(coop::PlayerId id) const {
  if (!roster_) {
    return {};
  }
  const auto found = std::ranges::find(roster_->players, id, &coop::RosterEntry::id);
  return found != roster_->players.end() ? found->partnerSpecies : std::string{};
}

} // namespace dwe::app
