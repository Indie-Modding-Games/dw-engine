#pragma once

#include <dwe/game/field/field.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace dwe::session {
class StoryAdapter;
}

namespace dwe::app {

// The field's NPC contacts the story runs in a co-op game: those of NPCs in another player's event
// or fighting another player's battle on this map touch no one here.
class CoopContacts {
public:
  // The NPCs (script ids) the other players' events hold here.
  void leaveNpcsBe(std::vector<std::int32_t> npcs) { npcsLeftBe_ = std::move(npcs); }
  // The NPCs (by slot) fighting another player's battle on this map.
  void leaveFightersBe(std::vector<std::size_t> slots) { fightersLeftBe_ = std::move(slots); }
  // The last field tick's contacts, less the fighters'.
  [[nodiscard]] std::vector<game::field::NpcContact> free(const game::field::Field& field) const;
  // Hands the free contacts to the story, which drops those of the held NPCs.
  void run(const game::field::Field& field, session::StoryAdapter& story) const;

private:
  std::vector<std::int32_t> npcsLeftBe_;
  std::vector<std::size_t> fightersLeftBe_;
};

} // namespace dwe::app
