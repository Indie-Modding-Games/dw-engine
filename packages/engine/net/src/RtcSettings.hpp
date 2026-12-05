#pragma once

#include <NetDatagram.hpp>

#include <string>
#include <vector>

namespace dwe::net {

// How a WebRTC link finds the other peer.
struct RtcSettings {
  // The signaling server (wss://...). Empty: none is set up, and the link fails with NoServer.
  std::string signalServer;
  // The STUN (and TURN) servers, as URLs ("stun:host:port"). The relay servers the signaling server
  // hands out with the room (signal.hpp: IceServer) are added to them.
  std::vector<std::string> iceServers;
  // Relay only: the route goes through a relay (TURN) server and never directly, so the other
  // player never sees this machine's address. Without a relay server it fails with NoRelay.
  bool relayOnly = false;
  // Once both peers are in the room, how long they may take to open a route.
  Millis connectTimeout{30000};
  // How many players a hosted room seats, host included (2 to MaxRoomSeats). Past the first guest
  // each one comes in through the host's next seat (hostSeat).
  int seats = 2;
};

} // namespace dwe::net
