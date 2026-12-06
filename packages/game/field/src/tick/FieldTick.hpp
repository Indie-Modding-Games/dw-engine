#pragma once

namespace dwe::game::field {

class Field;

// The parts of Field::tick: the start every tick runs, the holds, the fade in and the free field.
[[nodiscard]] bool startTick(Field& field, float seconds);
bool tickHeld(Field& field, float seconds, bool wasFollowing);
bool fadeInHolds(Field& field, float seconds);
void tickFree(Field& field, float seconds, bool wasFree, bool wasFollowing);
// The map's NPCs' tick, with the characters they avoid; `playerFree` lets them touch and talk.
void tickNpcs(Field& field, float seconds, bool playerFree);

} // namespace dwe::game::field
