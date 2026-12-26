#pragma once

#include <CoreError.hpp>
#include <FieldNpcs.hpp>
#include <NpcOrders.hpp>
#include <StoryNpcs.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <span>

namespace dwe::session {

class StoryNewGame;
class StoryScripts;

// The field's NPCs as the story sees them: the NPC orders, the sections the player's contacts ask
// for and the NPC whose event runs.
class StoryNpcContacts {
public:
  // The scripts and the new game's species table must outlive the contacts.
  StoryNpcContacts(StoryScripts& scripts, const StoryNewGame& newGame)
      : scripts_{&scripts}, newGame_{&newGame} {}

  // Builds the NPC orders and publishes them.
  core::Result<void> wire();
  // The field's NPCs the story's NPC orders change (story_npcs.hpp); they must outlive the
  // attachment, and nullptr detaches.
  void attachNpcs(game::field::FieldNpcs* npcs);
  // Puts a map record's NPC on the attached field as the map-head's spawn_npc does, without holding
  // the world: co-op shows at once an NPC another player's story change brings
  // (apps/docs/architecture/multiplayer.md). False when nothing spawned.
  bool spawnNpc(std::int64_t species, std::int64_t slot, bool autotalk);
  // When a script ends, every NPC a pause held moves again.
  void followHolds();
  // Asks for the sections of the NPCs the player touched or talked to in the last field tick, as
  // events, at the next frame; a running script drops them (tamer.c: checkMapInteraction). In a
  // co-op game the NPCs of `leftBe` (script ids) are in another player's event: their contacts go.
  void runNpcContacts(std::span<const game::field::NpcContact> contacts,
                      std::span<const std::int32_t> leftBe = {});
  // The script id of the NPC whose event the running script is, while it runs.
  [[nodiscard]] std::optional<std::int32_t> eventNpc() const;
  // The NPC whose event runs is no longer on the field (another player's battle took it off): the
  // event ends there. False when no such event runs.
  bool endEventOfGoneNpc();
  // The script id of the NPC whose section last ran from a contact (TALKED_TO_ENTITY): a battle
  // with no predefined enemies fights it.
  [[nodiscard]] std::optional<std::int32_t> talkedTo() const { return last_.talkedTo; }
  // The entity of that NPC (TALKED_TO_ENTITY is an entity: FirstNpcInstance + its slot), which
  // tells it apart from NPCs with the same script id; nothing when it is no longer on the field.
  [[nodiscard]] std::optional<std::int64_t> talkedEntity() const;
  // The entity of the field's NPC with a script id, the first by slot (script_value.c:
  // scriptIdToEntityId walks ENTITY_TABLE in order); nothing without the field or such an NPC.
  [[nodiscard]] std::optional<std::int64_t> npcEntity(std::int32_t scriptId) const;
  // The story picked the NPC with that script id for a fight: its entity, back on the map if a
  // battle took it off.
  std::optional<std::int64_t> fighter(std::int32_t scriptId);
  // The NPC orders, for the other orders that hold an NPC (a textbox's speaker: holdOwner); null
  // before the rules are read.
  [[nodiscard]] game::story::NpcOrders* npcOrders() { return orders_.get(); }

private:
  // The last contact whose section the runner took.
  struct Contact {
    std::optional<std::int32_t> talkedTo;
    std::optional<std::int32_t> eventNpc;
    std::optional<scene::Entity> talkedNpc;
  };

  [[nodiscard]] const game::field::FieldNpcs* field() const;

  StoryScripts* scripts_;
  const StoryNewGame* newGame_;
  std::unique_ptr<StoryNpcs> npcs_;
  std::unique_ptr<game::story::NpcOrders> orders_;
  // Whether a script ran at the end of the last tick.
  bool scriptRan_ = false;
  Contact last_;
};

} // namespace dwe::session
