#pragma once

#include <dwe/assets/digimon_table.hpp>
#include <dwe/screens/battle_intro.hpp>

#include <string_view>

namespace dwe::game::battle {
struct Combatant;
}

namespace dwe::app {

class BattleScreen;
class FieldFeature;

// Starts the battle a battle("npcs") command asks for against the NPCs of the field's map; a
// battle that cannot start logs why.
void startMapBattle(BattleScreen& screen, const assets::DigimonTable* species,
                    const FieldFeature& scene, std::string_view npcs);

// Where an enemy's anger mark hangs in the window (btl.c: renderFleeBubble): `lift` over the top of
// its species' height, over the map's NPC it is (the one of its species that the battle placed
// where it stood, in world axes). Nothing off the map's camera or without that NPC.
[[nodiscard]] screens::AngerAnchor angerAnchorOf(const FieldFeature& fieldScene,
                                                 const assets::DigimonTable* species,
                                                 const game::battle::Combatant& enemy, float lift);

} // namespace dwe::app
