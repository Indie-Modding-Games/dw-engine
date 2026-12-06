#pragma once

#include <string>

namespace dwe::assets {
struct MapTable;
} // namespace dwe::assets

namespace dwe::features::bird_transport {

// What the story's BirdTransport screen (call_routine 10) opens the talk with.
struct BirdTransportOpening {
  // Whether the story waits for the talk to close.
  bool waits = false;
  // The carrier's species: the map's NPC the routine's operand (variable 254) names; empty when
  // the map lacks it.
  std::string carrierSpecies;
  // The names of the places and the maps the story lock keeps closed; nullptr names none.
  const assets::MapTable* maps = nullptr;
};

} // namespace dwe::features::bird_transport
