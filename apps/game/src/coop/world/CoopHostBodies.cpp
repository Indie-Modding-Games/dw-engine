// The guests' bodies in the host's field: driven from the states their owners report (smoothed, as
// remote motion), put where the host goes, and corrected when refused too often.
#include <dwe/core/log.hpp>
#include <dwe/game/field/grid.hpp>

#include <utility>

#include "coop/snapshot/CoopSnapshot.hpp"
#include "coop/world/CoopHostWorldState.hpp"

namespace dwe::app {

namespace {

namespace coop = game::coop;

// The guest's ticks per second: its states' sequence counts them.
constexpr std::int64_t GuestTicksPerSecond = 60;
// Gym equipment is a few cells away; a held partner reported farther from its player is not drawn.
constexpr float HeldPartnerReach = 2000.0F;

// Where the state says its guest stands, when it is newer than the last and not from before the
// host moved it.
void noteWhereabouts(CoopHostRoaming& roaming, coop::PlayerId from,
                     const coop::PlayerState& state) {
  // Moved by the host to another map: what it reports from the old one says nothing of where.
  const auto moved = roaming.movedEpoch.find(from);
  const bool stale = moved != roaming.movedEpoch.end() && moved->second != state.epoch;
  if (moved != roaming.movedEpoch.end() && !stale) {
    roaming.movedEpoch.erase(moved);
  }
  const auto known = roaming.whereabouts.find(from);
  if (stale || (known != roaming.whereabouts.end() &&
                static_cast<std::int32_t>(state.sequence - known->second.sequence) <= 0)) {
    return;
  }
  roaming.whereabouts[from] = {.sequence = state.sequence,
                               .mapId = state.mapId,
                               .away = state.away,
                               .fighting = state.fighting};
  if (state.away) {
    roaming.states[from] = state;
  }
}

// The authority's verdict on a state, logged once per run of the same verdict.
coop::StateVerdict judge(CoopHostWorldState& s, coop::PlayerId from, const coop::PlayerState& state,
                         net::Millis now) {
  const coop::StateVerdict verdict = s.authority.accept(from, state, now);
  const auto last = s.bodies.verdicts.find(from);
  if (verdict != coop::StateVerdict::Accepted &&
      (last == s.bodies.verdicts.end() || last->second != verdict)) {
    // Once per run of the same verdict: a lagging guest refuses many in a row.
    core::logDebug("coop: player {}'s state {} refused: {}", from, state.sequence,
                   coop::stateVerdictName(verdict));
  }
  s.bodies.verdicts[from] = verdict;
  return verdict;
}

// `partner` smooths the guest's partner as its body; without it the partner follows the body.
void showHeld(game::field::Field& field, coop::PlayerId id, const CoopOwnerHeld& held,
              std::optional<game::field::CharacterState> partnerPose = std::nullopt) {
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

std::optional<game::field::CharacterState> partnerAt(const CoopHostBodies& bodies,
                                                     coop::PlayerId id, std::string_view mapId,
                                                     net::Millis now) {
  const auto held = bodies.held.find(id);
  const auto track = bodies.partnerTracks.find(id);
  if (held == bodies.held.end() || !held->second.partner || track == bodies.partnerTracks.end() ||
      track->second.mapId() != mapId) {
    return std::nullopt;
  }
  const auto pose = track->second.sample(now);
  return pose ? std::optional{fieldStateOf(*pose)} : std::nullopt;
}

// Back to its seat: on the map it left from, unless that is the host's or a group map.
bool returnToSeat(CoopHostWorldState& s, coop::PlayerId id, const std::string& mapId,
                  std::vector<CoopOutgoing>& out) {
  auto& returning = s.roaming.returning;
  const auto seat = returning.find(id);
  if (seat == returning.end()) {
    return false;
  }
  const coop::PlayerPose place = std::move(seat->second);
  returning.erase(seat);
  const auto& groupMap = s.roaming.groupMap;
  if (place.mapId == mapId || (groupMap && groupMap(place.mapId))) {
    return false;
  }
  auto correction = moveGuestTo(s, id, place);
  if (!correction) {
    return false;
  }
  core::logInfo("coop: player {} is back on {}, where it left", id, place.mapId);
  out.push_back({.to = id, .message = std::move(*correction)});
  return true;
}

// Joined or the group changed map: the guest stands where the host's field put its body.
void placeBody(CoopHostWorldState& s, game::field::Field& field, coop::PlayerId id,
               const game::field::CharacterState& body, std::optional<std::int32_t> arrivalExit,
               std::vector<CoopOutgoing>& out) {
  if (auto correction = s.authority.relocate(id, coopPoseOf(field.mapId(), body), arrivalExit)) {
    out.push_back({.to = id, .message = std::move(*correction)});
  }
  forgetTracks(s, id);
  showHeld(field, id, {});
  (void)field.drivePlayer(id, std::nullopt);
  s.bodies.placed.insert(id);
}

// Refused too often: back to its newest valid pose, on both sides.
bool correctBody(CoopHostWorldState& s, game::field::Field& field, coop::PlayerId id,
                 const game::field::CharacterState& body, std::vector<CoopOutgoing>& out) {
  auto correction = s.authority.correctionDue(id);
  if (!correction) {
    return false;
  }
  core::logInfo("coop: player {} corrected to its last valid place ({}, {})", id, correction->x,
                correction->z);
  game::field::CharacterState back = body;
  back.position = {static_cast<float>(correction->x), static_cast<float>(correction->y),
                   static_cast<float>(correction->z)};
  back.motion = scene::Motion::Idle;
  forgetTracks(s, id);
  showHeld(field, id, {});
  (void)field.drivePlayer(id, back);
  out.push_back({.to = id, .message = std::move(*correction)});
  return true;
}

void driveBody(CoopHostWorldState& s, game::field::Field& field, coop::PlayerId id,
               net::Millis now) {
  const std::string& mapId = field.mapId();
  const auto track = s.bodies.tracks.find(id);
  if (track == s.bodies.tracks.end() || track->second.mapId() != mapId) {
    return;
  }
  const auto held = s.bodies.held.find(id);
  showHeld(field, id, held != s.bodies.held.end() ? held->second : CoopOwnerHeld{},
           partnerAt(s.bodies, id, mapId, now));
  if (const auto pose = track->second.sample(now)) {
    const game::field::CharacterState driven = fieldStateOf(*pose);
    // The host's map is the judge of where a body can stand: a pose in a wall is not taken.
    if (game::field::fitsOnGrid(field.collision(), driven.position, field.rules().player.radius)) {
      (void)field.drivePlayer(id, driven);
    }
  }
}

void tickBody(CoopHostWorldState& s, game::field::Field& field, coop::PlayerId id,
              std::optional<std::int32_t> arrivalExit, net::Millis now,
              std::vector<CoopOutgoing>& out) {
  if (returnToSeat(s, id, field.mapId(), out)) {
    return;
  }
  const auto body = field.player(id);
  if (!body) {
    if (auto correction =
            s.bodies.placed.contains(id) ? s.authority.correctionDue(id) : std::nullopt) {
      out.push_back({.to = id, .message = std::move(*correction)});
    }
    return;
  }
  if (!s.bodies.placed.contains(id)) {
    placeBody(s, field, id, *body, arrivalExit, out);
    return;
  }
  if (!correctBody(s, field, id, *body, out)) {
    driveBody(s, field, id, now);
  }
}

} // namespace

void receiveGuestState(CoopHostWorldState& s, coop::PlayerId from, const coop::PlayerState& state,
                       net::Millis now) {
  if (state.player == from && s.authority.find(from) != nullptr) {
    s.roaming.heardPace[from] = s.roaming.paces;
    noteWhereabouts(s.roaming, from, state);
    if (state.away) {
      s.authority.heard(from, now);
      return;
    }
  }
  if (judge(s, from, state, now) != coop::StateVerdict::Accepted) {
    return;
  }
  const net::Millis sentAt{static_cast<std::int64_t>(state.sequence) * 1000 / GuestTicksPerSecond};
  (void)s.bodies.tracks[from].push(state.sequence, sentAt, *s.authority.find(from)->pose, now);
  if (state.partner) {
    const coop::HeldPartner& partner = *state.partner;
    (void)s.bodies.partnerTracks[from].push(state.sequence, sentAt,
                                            {.mapId = state.mapId,
                                             .x = partner.x,
                                             .y = partner.y,
                                             .z = partner.z,
                                             .yaw = partner.yaw,
                                             .motion = partner.motion},
                                            now);
  }
  s.bodies.held[from] = {.action = state.action, .partner = state.partner};
  s.roaming.states[from] = state;
}

void forgetTracks(CoopHostWorldState& s, coop::PlayerId id) {
  s.bodies.tracks.erase(id);
  s.bodies.partnerTracks.erase(id);
  s.bodies.held.erase(id);
}

std::optional<coop::PlayerCorrection> moveGuestTo(CoopHostWorldState& s, coop::PlayerId id,
                                                  const coop::PlayerPose& pose) {
  auto correction = s.authority.relocate(id, pose);
  if (!correction) {
    return std::nullopt;
  }
  CoopGuestWhereabouts& where = s.roaming.whereabouts[id];
  where.mapId = pose.mapId;
  where.away = false;
  where.fighting = false;
  s.roaming.movedEpoch[id] = correction->epoch;
  s.roaming.states.erase(id);
  forgetTracks(s, id);
  s.bodies.placed.insert(id);
  return correction;
}

std::vector<CoopOutgoing> tickHostBodies(CoopHostWorldState& s, game::field::Field& field,
                                         std::optional<std::int32_t> arrivalExit, net::Millis now) {
  std::vector<CoopOutgoing> out;
  for (const coop::PlayerRecord& record : s.authority.players()) {
    if (record.id != coop::HostPlayerId) {
      tickBody(s, field, record.id, arrivalExit, now, out);
    }
  }
  return out;
}

} // namespace dwe::app
