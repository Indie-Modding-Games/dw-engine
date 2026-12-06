#pragma once

#include <string>

namespace dwe::app {

// The online versus and rooms.
struct OnlineOptions {
  // The online versus' signaling server (--versus-server <wss://...>), over the game pack's
  // versus/network.yaml.
  std::string versusServer;
  // Set by --versus-loopback: the versus' other player is a second flow in this process over a
  // simulated network, which joins the room and picks on its own (a developer's way to play and
  // look at the versus with one machine).
  bool versusLoopback = false;
  // Set by --online-sample: the online rooms' screens show sample rooms and a sample room instead
  // of the network's (online_rooms.hpp), to look at them with one machine.
  bool onlineSample = false;
};

} // namespace dwe::app
