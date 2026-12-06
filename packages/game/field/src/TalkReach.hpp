#pragma once

#include <cstdint>

namespace dwe::game::field {

class Field;

// What a confirm reaches: the NPC the player faces, or the confirm cell it stands on.
class TalkReach {
public:
  explicit TalkReach(Field& field) : field_(&field) {}

  // A more generous talk range (an engine improvement, off by default as the original's): a
  // confirm reaches NPCs GenerousTalkAround further on every side of the player's square and
  // GenerousTalkAhead (instead of the rules' talkReach) the way it faces, standing or walking; and
  // on a cell that is not a confirm cell it reads the cell GenerousSignAhead ahead (a sign in front
  // of the player). It only reaches what the original's reach misses: an NPC the original reach
  // finds and the confirm cell under the player go first, then the cell ahead, then the NPCs the
  // wider range finds (so a large NPC next to the cell of its talk does not take the confirm).
  void setGenerous(bool on) { generous_ = on; }
  [[nodiscard]] bool generous() const { return generous_; }
  // What a confirm pressed now would reach (a touch screen's action button); NPCs first.
  enum class Interaction : std::uint8_t { None, Talk, Cell };
  [[nodiscard]] Interaction interaction() const;
  // The NPCs the player touches this frame, or talks to with confirm; true when one was.
  bool touchNpcs();
  // The confirm cell under the player (or the sign ahead with the generous range), 0 for none.
  [[nodiscard]] std::int32_t confirmCell() const;

private:
  Field* field_;
  bool generous_ = false;
};

} // namespace dwe::game::field
