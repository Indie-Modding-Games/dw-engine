#include <VersusLink.hpp>

#include <format>
#include <utility>
#include <variant>

namespace dwe::game::versus {

namespace {

std::size_t indexOf(Side side) {
  return static_cast<std::size_t>(side);
}

Side otherOf(Side side) {
  return side == Side::Host ? Side::Guest : Side::Host;
}

bool isChecksum(const net::Bytes& message) {
  return !message.empty() && message.front() == net::LockstepChecksumMessage;
}

LinkFailure failureOf(net::PeerFailure failure) {
  switch (failure) {
  case net::PeerFailure::None:
  case net::PeerFailure::Closed:
    return LinkFailure::Disconnected;
  case net::PeerFailure::NoServer:
    return LinkFailure::NoServer;
  case net::PeerFailure::ServerUnreachable:
    return LinkFailure::ServerUnreachable;
  case net::PeerFailure::WrongCode:
    return LinkFailure::WrongCode;
  case net::PeerFailure::RoomFull:
    return LinkFailure::RoomFull;
  case net::PeerFailure::TimedOut:
    return LinkFailure::TimedOut;
  case net::PeerFailure::NoRoute:
    return LinkFailure::NoRoute;
  case net::PeerFailure::Refused:
    return LinkFailure::Refused;
  case net::PeerFailure::NoRelay:
    return LinkFailure::NoRelay;
  }
  return LinkFailure::Disconnected;
}

LinkFailure failureOf(LeaveReason reason) {
  switch (reason) {
  case LeaveReason::Quit:
    return LinkFailure::Left;
  case LeaveReason::ProtocolMismatch:
    return LinkFailure::ProtocolMismatch;
  case LeaveReason::VersionMismatch:
    return LinkFailure::VersionMismatch;
  case LeaveReason::ContentMismatch:
    return LinkFailure::ContentMismatch;
  case LeaveReason::BadLineup:
    return LinkFailure::BadLineup;
  case LeaveReason::Desync:
    return LinkFailure::Desync;
  case LeaveReason::SpeciesMissing:
    return LinkFailure::SpeciesMissingThere;
  case LeaveReason::SpeciesDiffers:
    return LinkFailure::SpeciesDiffers;
  }
  return LinkFailure::Left;
}

} // namespace

VersusLink::VersusLink(net::PeerLink& link, Side side, Identity identity, LinkTimeouts timeouts,
                       net::ContentPrints species)
    : VersusHandshake{side, std::move(identity), timeouts}, VersusRounds{link},
      species_{std::move(species)} {}

VersusLink VersusLink::host(net::PeerLink& link, Identity identity, SeriesSetup setup,
                            LinkTimeouts timeouts, net::ContentPrints species) {
  VersusLink versus{link, Side::Host, std::move(identity), timeouts, std::move(species)};
  versus.agree(setup);
  versus.startSeries(setup.battles);
  return versus;
}

VersusLink VersusLink::guest(net::PeerLink& link, Identity identity, LinkTimeouts timeouts,
                             net::ContentPrints species) {
  VersusLink versus{link, Side::Guest, std::move(identity), timeouts, std::move(species)};
  versus.send(Hello{.identity = versus.identity()});
  return versus;
}

void VersusLink::poll(net::Millis now) {
  pollWire(now);
  while (std::optional<net::Bytes> message = wire().receive(net::Lane::Reliable)) {
    if (phase() == LinkPhase::Failed) {
      continue;
    }
    take(*message);
  }
  while (std::optional<net::Bytes> message = wire().receive(net::Lane::Unreliable)) {
    if (phase() != LinkPhase::Failed) {
      takeInputs(*message);
    }
  }
  if (phase() == LinkPhase::Failed || phase() == LinkPhase::Finished) {
    return;
  }
  if (wire().state() == net::PeerState::Failed) {
    fail(failureOf(wire().failure()));
    return;
  }
  if (wire().state() != net::PeerState::Open) {
    return;
  }
  markOpen(now);
  sendInputsWhenDue();
  if (side() == Side::Guest && phase() == LinkPhase::Connecting) {
    if (answerOverdue(now)) {
      fail(LinkFailure::NoAnswer);
    }
    return;
  }
  const std::optional<net::Millis> heard = wire().lastHeard();
  if (heard && now - *heard >= timeouts().silence) {
    fail(LinkFailure::Silence);
  }
}

core::Result<void> VersusLink::sendLineup(std::vector<VersusFighter> fighters) {
  if (phase() != LinkPhase::Lineups || lineups_.at(indexOf(side()))) {
    return core::fail("the versus lineup goes once, after the welcome");
  }
  if (static_cast<std::int32_t>(fighters.size()) != setup()->battles) {
    return core::fail(std::format("the series has {} battles, not {} partners", setup()->battles,
                                  fighters.size()));
  }
  send(Lineup{.fighters = fighters});
  lineups_.at(indexOf(side())) = std::move(fighters);
  beginPlayingIfReady();
  return {};
}

core::Result<void> VersusLink::startRound() {
  if (!roundCanStart()) {
    return core::fail("no versus battle can start now");
  }
  begin(indexOf(side()), setup()->inputDelay, static_cast<std::uint32_t>(series().round()));
  return {};
}

void VersusLink::leave(LeaveReason reason) {
  if (phase() != LinkPhase::Failed) {
    fail(LinkFailure::Left, reason);
  }
}

void VersusLink::take(const net::Bytes& message) {
  if (isChecksum(message)) {
    takeChecksum(message);
    return;
  }
  auto decoded = decode(message);
  if (!decoded || !*decoded) {
    fail(LinkFailure::Damaged);
    return;
  }
  handle(**decoded);
}

void VersusLink::handle(const Message& message) {
  if (const auto* hello = std::get_if<Hello>(&message)) {
    if (side() == Side::Host && phase() == LinkPhase::Connecting && greet(hello->identity)) {
      send(Welcome{.identity = identity(), .setup = *setup()});
      enter(LinkPhase::Lineups);
    }
  } else if (const auto* welcome = std::get_if<Welcome>(&message)) {
    if (side() == Side::Guest && phase() == LinkPhase::Connecting && greet(welcome->identity)) {
      agree(welcome->setup);
      startSeries(welcome->setup.battles);
      enter(LinkPhase::Lineups);
    }
  } else if (const auto* lineup = std::get_if<Lineup>(&message)) {
    takeLineup(*lineup);
  } else if (const auto* over = std::get_if<RoundOver>(&message)) {
    heardResult(*over);
  } else if (const auto* left = std::get_if<Leave>(&message)) {
    fail(failureOf(left->reason), std::nullopt, left->speciesName);
  }
}

void VersusLink::takeLineup(const Lineup& lineup) {
  auto& theirs = lineups_.at(indexOf(otherOf(side())));
  if (phase() != LinkPhase::Lineups || theirs) {
    return;
  }
  if (static_cast<std::int32_t>(lineup.fighters.size()) != setup()->battles) {
    fail(LinkFailure::BadLineup, LeaveReason::BadLineup);
    return;
  }
  for (const VersusFighter& fighter : lineup.fighters) {
    switch (net::checkPrint(species_, fighter.species, fighter.speciesPrint)) {
    case net::PrintCheck::Same:
      break;
    case net::PrintCheck::Missing:
      fail(LinkFailure::SpeciesMissingHere, LeaveReason::SpeciesMissing, fighter.speciesName);
      return;
    case net::PrintCheck::Differs:
      fail(LinkFailure::SpeciesDiffers, LeaveReason::SpeciesDiffers, fighter.speciesName);
      return;
    }
  }
  theirs = lineup.fighters;
  beginPlayingIfReady();
}

bool VersusLink::greet(const Identity& other) {
  const std::optional<LeaveReason> mismatch = meet(other);
  if (mismatch) {
    fail(failureOf(*mismatch), *mismatch);
  }
  return !mismatch;
}

void VersusLink::beginPlayingIfReady() {
  if (lineups_[0] && lineups_[1]) {
    enter(LinkPhase::Playing);
  }
}

} // namespace dwe::game::versus
