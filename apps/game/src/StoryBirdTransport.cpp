#include "StoryBirdTransport.hpp"

#include <string>
#include <utility>

namespace dwe::app {

bool openBirdTransport(features::bird_transport::BirdTransportPort& transport,
                       const session::StoryScreenRequest& request,
                       const features::field::FieldQueries& field) {
  if (request.screen != session::StoryScreen::BirdTransport) {
    return false;
  }
  // tickBirdraTransport reads the carrier from variable 254 (showMapHeadTextbox, setupBoxOrigin):
  // the map's NPC with that script id, by its species.
  std::string carrier;
  for (const auto& npc : field.map().npcs) {
    if (npc.scriptId == request.first && npc.digimon) {
      carrier = *npc.digimon;
    }
  }
  transport.open(
      {.waits = request.waits, .carrierSpecies = std::move(carrier), .maps = field.mapTable()});
  return true;
}

} // namespace dwe::app
