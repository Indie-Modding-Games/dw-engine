#include <RoomSession.hpp>

#include <utility>

namespace dwe::net {

RoomSession::RoomSession(RoomSessionDesc desc)
    : identity_{.hosting = desc.hosting,
                .listed = desc.listed,
                .code = std::move(desc.code),
                .token = {}},
      notices_{std::move(desc.server), std::move(desc.open)} {}

void RoomSession::enter(RoomPhase next) {
  const std::optional<RoomPhase> from = phases_.enter(next, identity_.code);
  if (!from) {
    return;
  }
  notices_.phaseChanged();
  if (next == RoomPhase::Connected) {
    if (*from == RoomPhase::Ready && !notices_.connectedRefused()) {
      notify("connected");
    }
  } else if (next == RoomPhase::Ready) {
    notify("ready");
  } else if (next == RoomPhase::Playing) {
    notify("playing");
  } else if (next == RoomPhase::Closed && phases_.connectedOnce()) {
    // An open room leaves the list with its room; one whose peers met stays until told.
    notify("closed");
  }
}

void RoomSession::notify(std::string state) {
  if (!identity_.hosting || !listed() || !notices_.available()) {
    return;
  }
  notices_.queue(std::move(state));
  poll();
}

void RoomSession::observe(const PeerLink& link) {
  const RoomPhase phase = phases_.phase();
  if (phase == RoomPhase::Closed) {
    return;
  }
  if (identity_.code.empty() && !link.roomCode().empty()) {
    identity_.code = link.roomCode();
    identity_.token = link.roomToken();
    if (identity_.hosting) {
      enter(RoomPhase::Open);
    }
  }
  if (link.state() == PeerState::Failed) {
    phases_.endedBy(link.failure());
    enter(RoomPhase::Closed);
    return;
  }
  const RoomPhase now = phases_.phase();
  if (link.peerFound() && (now == RoomPhase::Connecting || now == RoomPhase::Open)) {
    enter(RoomPhase::Connected);
  }
}

void RoomSession::markReady(bool ready) {
  enter(ready ? RoomPhase::Ready : RoomPhase::Connected);
}

void RoomSession::markPlaying() {
  enter(RoomPhase::Playing);
}

void RoomSession::close(std::string reason) {
  if (phases_.phase() == RoomPhase::Closed) {
    return;
  }
  phases_.endedBecause(std::move(reason));
  enter(RoomPhase::Closed);
}

void RoomSession::poll(Millis now) {
  const RoomPhase phase = phases_.phase();
  const bool repeats = phase == RoomPhase::Ready || phase == RoomPhase::Playing ||
                       (phase == RoomPhase::Connected && !notices_.connectedRefused());
  if (notices_.refreshDue(repeats, now)) {
    notify(std::string{roomPhaseName(phase)});
  }
  poll();
}

void RoomSession::poll() {
  notices_.poll(identity_);
}

} // namespace dwe::net
