#pragma once

#include <PeerLink.hpp>
#include <VersusProtocol.hpp>

#include <cstdint>
#include <optional>
#include <string>

namespace dwe::game::versus {

// What the two machines are doing together.
enum class LinkPhase : std::uint8_t {
  // The host waits for a guest; the guest waits for the host's welcome.
  Connecting,
  // Both know the series and pick their partners.
  Lineups,
  // Both lineups are in: the battles are played one by one.
  Playing,
  // The series is over and both said so.
  Finished,
  // It ended early: failure() says why.
  Failed,
};

enum class LinkFailure : std::uint8_t {
  None,
  // The host did not answer in time.
  NoAnswer,
  // Nothing came from the other machine for too long.
  Silence,
  // The other machine left (Leave::Quit) or this one did.
  Left,
  ProtocolMismatch,
  VersionMismatch,
  ContentMismatch,
  BadLineup,
  // An installed species of a lineup (failedSpecies()): this machine does not have it, the other
  // one does not, or each has another version of it.
  SpeciesMissingHere,
  SpeciesMissingThere,
  SpeciesDiffers,
  // The battles stopped playing alike (a checksum or a result differed).
  Desync,
  // A message could not be read.
  Damaged,
  // The connection (net::PeerFailure): no signaling server set up, the server out of reach, no
  // room with that code, a room that already has two players, no route in time, no direct route
  // between the two machines, a connection that closed, a room the server refused (a limit), or
  // relay only without a relay server.
  NoServer,
  ServerUnreachable,
  WrongCode,
  RoomFull,
  TimedOut,
  NoRoute,
  Disconnected,
  Refused,
  NoRelay,
};

// The peer link the versus messages go over, the phase the two machines are in and why it failed.
class VersusWire {
public:
  [[nodiscard]] const net::PeerLink& peerLink() const { return *link_; }
  [[nodiscard]] LinkPhase phase() const { return phase_; }
  [[nodiscard]] LinkFailure failure() const { return failure_; }
  // The name of the species a species' failure is about; empty for any other.
  [[nodiscard]] const std::string& failedSpecies() const { return failedSpecies_; }

protected:
  explicit VersusWire(net::PeerLink& link) : link_{&link} {}
  [[nodiscard]] net::PeerLink& wire() { return *link_; }
  [[nodiscard]] net::Millis now() const { return now_; }
  void pollWire(net::Millis now);
  void enter(LinkPhase phase) { phase_ = phase; }
  void send(const Message& message);
  // Fails once with `failure`; with `tell` the other side hears why first.
  void fail(LinkFailure failure, std::optional<LeaveReason> tell = std::nullopt,
            std::string species = {});

private:
  net::PeerLink* link_;
  net::Millis now_{0};
  LinkPhase phase_ = LinkPhase::Connecting;
  LinkFailure failure_ = LinkFailure::None;
  std::string failedSpecies_;
};

} // namespace dwe::game::versus
