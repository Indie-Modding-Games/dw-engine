#include <CoreLog.hpp>
#include <FieldNpcs.hpp>

#include <utility>

namespace dwe::game::field {

FieldNpcs::FieldNpcs(scene::World& world, NpcRules rules, float frameSeconds)
    : roster_{world}, scripts_{roster_}, mirrors_{world, roster_},
      talk_{world, roster_, rules.talkReach},
      walk_{world, roster_, talk_, std::move(rules), frameSeconds}, absences_{roster_, scripts_} {}

void FieldNpcs::enterMap(std::span<const assets::MapNpc> records) {
  roster_.enterMap(records);
  talk_.clearContacts();
  walk_.enterMap();
  absences_.clear();
}

bool FieldNpcs::spawn(const NpcSpawn& spawn) {
  absences_.remember(spawn);
  if (roster_.record(spawn.slot) != nullptr && absences_.keepsOff(spawn.slot)) {
    core::logDebug("[npc] slot {} stays off the map: the loaded save had a battle take it off",
                   spawn.slot);
    return false;
  }
  if (!roster_.spawn(spawn)) {
    return false;
  }
  absences_.arrived(spawn.slot);
  scripts_.noteArrival();
  return true;
}

} // namespace dwe::game::field
