#pragma once

#include <CoopProtocol.hpp>

#include <string>

namespace dwe::app {

// What the lobby tells the co-op glue, on the co-op feature's bus (CoopFeature::bus).

// The host started the game: the title asks for the save it hosts.
struct CoopHostStartAsked {};

// A guest readied: the title asks for the profile whose partner and bag it brings.
struct CoopGuestProfileAsked {};

// The host changed who may join its game under way (the pause menu's option too).
struct CoopOpenToJoinChanged {
  bool open = true;
};

// The host changed how the group roams.
struct CoopRoamChanged {
  game::coop::CoopRoam roam = game::coop::CoopRoam::Free;
};

// The host's world reached a guest: the save its game starts on.
struct CoopHostWorldArrived {
  std::string saveText;
};

} // namespace dwe::app
