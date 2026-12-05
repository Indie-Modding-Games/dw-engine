#include "coop/world/CoopGuestWorld.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <numbers>
#include <variant>

#include "coop/snapshot/CoopSnapshot.hpp"

namespace dwe::app {

namespace {

namespace coop = game::coop;

// How often a guest reports its transform: every third 60 Hz tick, as the host's snapshots.
constexpr std::uint64_t ReportTicks = 3;

CoopGuestMove moveOf(const coop::PlayerCorrection& correction, bool beside) {
  return {.map = correction.mapId,
          .exit = correction.exit,
          .at = {.position = {static_cast<float>(correction.x), static_cast<float>(correction.y),
                              static_cast<float>(correction.z)},
                 .yaw = static_cast<float>(correction.yaw) * (std::numbers::pi_v<float> * 2.0F) /
                        65536.0F},
          .beside = beside};
}

// Arrived (or already there): from now on the reports carry this correction's epoch.
std::optional<CoopGuestMove> arrive(CoopGuestPlacement& placement, const game::field::Field& field,
                                    const CoopGuestMove& move) {
  const coop::PlayerCorrection& correction = *placement.pending;
  core::logInfo("coop: placed by the host on {} at ({}, {}), epoch {}", correction.mapId,
                correction.x, correction.z, correction.epoch);
  placement.epoch = correction.epoch;
  placement.placedOn = correction.mapId;
  placement.pending.reset();
  placement.pendingBeside = false;
  placement.asked = false;
  placement.zoneLead.reset();
  if (!move.beside && field.terrain().mapId() == move.map &&
      glm::distance(field.actors().host().state().position, move.at.position) > 1.0F) {
    return move;
  }
  return std::nullopt;
}

} // namespace

void CoopGuestWorld::receive(const coop::Message& message) {
  CoopGuestInbox& inbox = state_.inbox;
  if (const auto* correction = std::get_if<coop::PlayerCorrection>(&message)) {
    if (correction->player == state_.self) {
      CoopGuestPlacement& placement = state_.placement;
      placement.pending = *correction;
      placement.pendingBeside = placement.goingTo == correction->mapId;
      placement.goingTo.reset();
    }
  } else if (const auto* roster = std::get_if<coop::Roster>(&message)) {
    if (!state_.roster || coop::sequenceNewer(roster->revision, state_.roster->revision)) {
      state_.roster = *roster;
    }
  } else if (const auto* ground = std::get_if<coop::GroundItems>(&message)) {
    state_.world.ground.receive(*ground);
  } else if (const auto* answer = std::get_if<coop::ClaimAnswer>(&message)) {
    inbox.answers.push_back(*answer);
  } else if (const auto* piles = std::get_if<coop::PoopPiles>(&message)) {
    inbox.piles.push_back(*piles);
  } else if (const auto* pileAnswer = std::get_if<coop::PileAnswer>(&message)) {
    inbox.pileAnswers.push_back(*pileAnswer);
  } else if (const auto* taken = std::get_if<coop::GroundTaken>(&message)) {
    inbox.groundTaken.push_back(*taken);
  } else if (const auto* gone = std::get_if<coop::NpcsGone>(&message)) {
    inbox.gone.push_back(*gone);
  } else if (const auto* battle = std::get_if<coop::LeadBattle>(&message)) {
    inbox.leadBattles.push_back(*battle);
  } else if (std::holds_alternative<coop::WorldChange>(message) ||
             std::holds_alternative<coop::WorldSync>(message) ||
             std::holds_alternative<coop::MapEdits>(message)) {
    inbox.world.push_back(message);
  }
}

std::optional<CoopGuestWorld::Move> CoopGuestWorld::apply(const game::field::Field& field,
                                                          bool moving) {
  CoopGuestPlacement& placement = state_.placement;
  if (!placement.pending) {
    return std::nullopt;
  }
  const coop::PlayerCorrection& correction = *placement.pending;
  Move move = moveOf(correction, placement.pendingBeside);
  if (field.transition().mapChangePending() || moving) {
    // On its way (the host's move, or one of the guest's own story): wait for the arrival.
    return std::nullopt;
  }
  if (!placement.asked && correction.exit && placement.epoch != 0 &&
      placement.placedOn == correction.mapId && field.terrain().mapId() == correction.mapId) {
    core::logInfo("coop: the host loaded {} again: this game loads it again too", correction.mapId);
    placement.asked = true;
    placement.zoneLead.reset();
    move.reload = true;
    return move;
  }
  if (field.terrain().mapId() == correction.mapId &&
      (placement.asked || glm::distance(field.actors().host().state().position, move.at.position) <= 1.0F)) {
    return arrive(placement, field, move);
  }
  if (!placement.asked && placement.epoch != 0 && placement.placedOn != correction.mapId &&
      field.terrain().mapId() != correction.mapId) {
    if (!placement.zoneLead) {
      placement.zoneLead = CoopZoneLeadTicks;
      placement.zoneChange = ZoneChange{.map = correction.mapId, .epoch = correction.epoch};
    }
    if (*placement.zoneLead > 0) {
      --*placement.zoneLead;
      return std::nullopt;
    }
  }
  // Not there yet: ask for it (again, when a story warp of the guest's own took it elsewhere).
  placement.zoneLead.reset();
  placement.asked = true;
  if (field.terrain().mapId() != correction.mapId) {
    core::logInfo("coop: the host leads to {}", correction.mapId);
  }
  return move;
}

std::optional<coop::PlayerState> CoopGuestWorld::report(const game::field::Field& field,
                                                        bool moving, std::uint64_t tick, bool away,
                                                        const CoopSceneClips& own) const {
  const CoopGuestPlacement& placement = state_.placement;
  if (tick % ReportTicks != 0 || placement.pending || placement.epoch == 0 ||
      field.terrain().mapId().empty()) {
    return std::nullopt;
  }
  if (away) {
    return coop::PlayerState{.player = state_.self,
                             .sequence = static_cast<std::uint32_t>(tick),
                             .epoch = placement.epoch,
                             .mapId = field.terrain().mapId(),
                             .away = true,
                             .fighting = state_.fighting};
  }
  if (field.transition().mapChangePending() || moving) {
    return std::nullopt;
  }
  const coop::PlayerPose pose = coopPoseOf(field.terrain().mapId(), field.actors().host().state());
  // The host draws the partner where this game has it, not on its own drifting follow.
  const coop::PlayerPose at = coopPoseOf(field.terrain().mapId(), field.actors().partner().state());
  const coop::HeldPartner partner{
      .x = at.x,
      .y = at.y,
      .z = at.z,
      .yaw = at.yaw,
      .motion = at.motion,
      .action = coopActionOf(field.stage().script().clipOf(field.actors().partner().entity()), own.partner)};
  return coop::PlayerState{.player = state_.self,
                           .sequence = static_cast<std::uint32_t>(tick),
                           .epoch = placement.epoch,
                           .mapId = pose.mapId,
                           .x = pose.x,
                           .y = pose.y,
                           .z = pose.z,
                           .yaw = pose.yaw,
                           .motion = pose.motion,
                           .action =
                               coopActionOf(field.stage().script().clipOf(field.actors().host().entity()), own.player),
                           .teleports = pose.teleports,
                           .partner = partner,
                           .fighting = state_.fighting};
}

std::optional<coop::PartnerForm> CoopGuestWorld::partnerForm(std::string_view species,
                                                             std::uint64_t tick) {
  constexpr std::uint64_t ResendTicks = 60;
  if (!state_.roster || species.empty() || rosterPartnerOf(state_, state_.self) == species) {
    return std::nullopt;
  }
  if (state_.formSent == species && state_.formSentAt && tick - *state_.formSentAt < ResendTicks) {
    return std::nullopt;
  }
  state_.formSent = std::string{species};
  state_.formSentAt = tick;
  return coop::PartnerForm{.player = state_.self, .species = state_.formSent};
}

std::optional<coop::LeadNpcs> CoopGuestWorld::leadNpcs(const game::field::Field& field,
                                                       std::uint64_t tick) {
  const std::string& mapId = field.terrain().mapId();
  if (tick % (rosterSharesMap(state_, mapId) ? CoopLeadTicks : CoopLeadAloneTicks) != 0 ||
      field.transition().mapChangePending() || !rosterLeads(state_, mapId)) {
    return std::nullopt;
  }
  return makeCoopLeadNpcs(field, mapId, state_.self, ++state_.lead.tick);
}

bool rosterLeads(const CoopGuestWorldState& s, std::string_view mapId) {
  if (!s.roster || mapId.empty()) {
    return false;
  }
  const auto self = std::ranges::find(s.roster->players, s.self, &coop::RosterEntry::id);
  return self != s.roster->players.end() && self->lead && self->mapId == mapId;
}

bool rosterSharesMap(const CoopGuestWorldState& s, std::string_view mapId) {
  return s.roster && std::ranges::any_of(s.roster->players, [&](const coop::RosterEntry& entry) {
           return entry.id != s.self && entry.mapId == mapId;
         });
}

bool rosterHostOn(const CoopGuestWorldState& s, std::string_view mapId) {
  if (!s.roster) {
    return true;
  }
  const auto host =
      std::ranges::find(s.roster->players, coop::HostPlayerId, &coop::RosterEntry::id);
  return host == s.roster->players.end() || host->mapId == mapId;
}

std::string rosterPartnerOf(const CoopGuestWorldState& s, coop::PlayerId id) {
  if (!s.roster) {
    return {};
  }
  const auto found = std::ranges::find(s.roster->players, id, &coop::RosterEntry::id);
  return found != s.roster->players.end() ? found->partnerSpecies : std::string{};
}

bool CoopGuestSession::inSession(coop::PlayerId id) const {
  return !s_->roster || std::ranges::any_of(s_->roster->players,
                                            [id](const auto& entry) { return entry.id == id; });
}

std::optional<coop::PlayerId> CoopGuestSession::leadOf(std::string_view mapId) const {
  if (!s_->roster || mapId.empty()) {
    return std::nullopt;
  }
  const auto& players = s_->roster->players;
  const auto lead = std::ranges::find_if(players, [&](const coop::RosterEntry& entry) {
    return entry.lead && entry.mapId == mapId && coop::validGuest(entry.id);
  });
  return lead != players.end() ? std::optional{lead->id} : std::nullopt;
}

std::vector<coop::PlayerId> CoopGuestSession::playersOn(std::string_view mapId) const {
  std::vector<coop::PlayerId> players;
  if (s_->roster && !mapId.empty()) {
    for (const coop::RosterEntry& entry : s_->roster->players) {
      if (entry.mapId == mapId) {
        players.push_back(entry.id);
      }
    }
  }
  return players;
}

std::vector<coop::PlayerId> CoopGuestSession::otherGuests() const {
  std::vector<coop::PlayerId> guests;
  if (s_->roster) {
    for (const coop::RosterEntry& entry : s_->roster->players) {
      if (entry.id != s_->self && coop::validGuest(entry.id)) {
        guests.push_back(entry.id);
      }
    }
  }
  return guests;
}

} // namespace dwe::app
