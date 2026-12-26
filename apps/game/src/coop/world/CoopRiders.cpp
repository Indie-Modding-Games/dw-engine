#include "coop/world/CoopRiders.hpp"

#include <MapDocument.hpp>

#include <algorithm>
#include <utility>
#include <vector>

#include "coop/world/CoopHostWorldState.hpp"

namespace dwe::app {

namespace {

namespace coop = game::coop;

bool sitsOn(const CoopHostWorldState& s, const coop::PlayerState& state,
            std::string_view figuresMap, std::int32_t figure) {
  return state.riding == figure && coopFiguresMapOn(s, state.mapId) == figuresMap;
}

} // namespace

const std::string& coopFiguresMapOn(const CoopHostWorldState& s, const std::string& mapId) {
  const CoopHostRoaming& roaming = s.roaming;
  if (mapId == s.authority.worldMap()) {
    return roaming.hostFiguresMap.empty() ? mapId : roaming.hostFiguresMap;
  }
  const auto known = roaming.figuresMaps.find(assets::figureKeyOf(mapId));
  return known != roaming.figuresMaps.end() ? known->second : mapId;
}

bool coopRiddenByOther(const CoopHostWorldState& s, coop::PlayerId who, std::string_view figuresMap,
                       std::int32_t figure) {
  if (who != coop::HostPlayerId && s.roaming.hostRiding == figure &&
      coopFiguresMapOn(s, s.authority.worldMap()) == figuresMap) {
    return true;
  }
  return std::ranges::any_of(s.roaming.states, [&](const auto& entry) {
    return entry.first != who && sitsOn(s, entry.second, figuresMap, figure);
  });
}

void shareCoopRiders(CoopHostWorldState& s, game::field::Field& field) {
  CoopHostRoaming& roaming = s.roaming;
  const std::string& mapId = field.terrain().mapId();
  const std::string& figuresMap = coopFiguresMapOn(s, mapId);
  const game::field::FigureOnMap* own = field.stage().ride().figure();
  roaming.hostRiding = own != nullptr ? std::optional{own->key} : std::nullopt;
  std::vector<game::field::FigureRider> riders;
  for (auto& [id, state] : roaming.states) {
    if (own != nullptr && sitsOn(s, state, figuresMap, own->key)) {
      // Both got on in the same tick: the host keeps it, and the guest's next states are refused.
      state.riding.reset();
    }
    if (state.riding && coopFiguresMapOn(s, state.mapId) == figuresMap) {
      riders.push_back({.id = id,
                        .figure = *state.riding,
                        .entity = state.mapId == mapId ? field.actors().guests().playerEntity(id)
                                                       : std::nullopt});
    }
  }
  field.stage().riders().set(std::move(riders));
}

} // namespace dwe::app
