#pragma once

#include <Battle.hpp>
#include <BattleCombatant.hpp>
#include <InventoryStacking.hpp>
#include <PartnerMoves.hpp>
#include <PartnerState.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dwe::session {

// A tournament match's songs: the arena's font (std_setup.c: STD_initializeTournament, STD_MUSIC)
// and its tracks for the fight (STD_combatMain) and the won or lost match (STD_deinitializeCombat).
struct MatchMusic {
  std::int64_t font = 0;
  std::int64_t fight = 0;
  std::int64_t won = 0;
  std::int64_t lost = 0;

  // The track the match's end plays: the won match's or the lost one's, none after a draw
  // (STD_deinitializeCombat(1, 1) plays nothing).
  [[nodiscard]] std::optional<std::int64_t> endTrack(game::battle::Outcome outcome,
                                                     bool draw) const {
    if (draw) {
      return std::nullopt;
    }
    return outcome == game::battle::Outcome::Victory ? won : lost;
  }
};

// A partner from another game that fights in this one's world: a co-op guest's
// (apps/docs/architecture/multiplayer.md, §6 decision 3), as its own game has it. The adapter
// builds its fighter from this game's tables, as it builds the partner's.
struct VisitingPartner {
  std::string species;
  // The stats in the original's order (StatBlock), and HP and MP now.
  game::partner::StatBlock stats;
  std::int32_t hp = 0;
  std::int32_t mp = 0;
  std::int32_t chargeMode = 0;
  // The positions of its species' moves equipped in the four places.
  std::array<std::optional<MoveSlot>, game::battle::EquippedSlots> equipped{};
  game::battle::PartnerCondition condition;
  game::battle::Stance startStance = game::battle::Stance::Aggressive;
};

// Another player's partner fighting beside the partner in a co-op battle
// (apps/docs/architecture/coop-combat.md §4.1): a guest's visiting partner, or none for this
// session's own (the host's partner joining a guest's battle); where it and its player stand, and
// that player's id.
struct BattleAlly {
  std::optional<VisitingPartner> visitor;
  game::battle::Point partner;
  game::battle::Point tamer;
  std::uint8_t owner = 0;
};

// A co-op friendly duel's other side (apps/docs/architecture/coop-combat.md, "Friendly duels"):
// another player's partner as the battle's commanded rival, where it stands, and its player.
struct BattleDuel {
  VisitingPartner rival;
  game::battle::Point position;
  std::uint8_t owner = 0;
};

// A battle the game or a script starts: everything but the partner, which the adapter builds from
// the session.
struct BattleRequest {
  std::vector<game::battle::Combatant> enemies;
  bool scripted = false;
  bool tamerless = false;
  std::string map;
  // Where the tamer and the partner stand on the field when it starts, in world axes, as the
  // enemies' positions.
  game::battle::Point tamer;
  game::battle::Point partner;
  game::battle::BattleKind kind = game::battle::BattleKind::Normal;
  // A tournament match's clock in seconds (game::battle::BattleSetup::timeLimit).
  std::optional<std::int32_t> timeLimit;
  // The resident that joins the city if the partner wins; the session decides it (the story's
  // recruit triggers).
  std::optional<std::string> recruitOnVictory;
  // A tournament match's own songs instead of the battle's (none: the battle's).
  std::optional<MatchMusic> matchMusic;
  // The story named its enemies (btl.c: loadBattleData's IS_PREDEFINED_BATTLE, the script's
  // variable 250 at 1): it plays the event battle theme unless its first enemy is the boss.
  bool predefined = false;
  // Another game's partner fights instead of this session's (a co-op guest's battle): the session's
  // partner takes no part, and finishVisitor gives the result back.
  std::optional<VisitingPartner> visitor;
  // A co-op battle's other partners (game::battle::BattleSetup::allies), in their order.
  std::vector<BattleAlly> allies;
  // A co-op battle's difficulty (game::battle::BattleSetup::coopScaling); off outside co-op.
  game::battle::CoopScaling coopScaling;
  // A friendly duel: the rival is the one enemy, and nothing of the session hears of the battle.
  std::optional<BattleDuel> duel;
  // No bag this fight (game::battle::BattleSetup::noItems).
  bool noItems = false;
};

// Where a versus battle's two fighters stand, on which map, and the spot off the field the
// fighters walk around, as the player stands in other battles (no one stands there in a versus).
struct VersusPlacement {
  std::string map;
  game::battle::Point host;
  game::battle::Point guest;
  game::battle::Point bystander;
};

// Where both machines place the fighters without an arena's start: no map, the rules' arena radius
// holds them, the host's fighter south and the guest's north, and nobody standing aside.
[[nodiscard]] inline VersusPlacement openVersusPlacement() {
  return {.map = "",
          .host = {.x = 0, .z = -300},
          .guest = {.x = 0, .z = 300},
          .bystander = {.x = 0, .z = -4000}};
}

// What a finished battle left, besides the partner's state: for the result screen and the recycle
// shop.
struct BattleAftermath {
  // The stat raises as the partner took them (each stops at the care limits).
  game::partner::StatBlock statGains;
  // The stats before those raises: the end box counts up from them (battle_ui.c:
  // renderPostBattleStatsBox).
  game::partner::StatBlock statsBefore;
  // The moves learned that it did not know.
  std::vector<std::string> learnedMoves;
  // The items the beaten enemies left: item.c: spawnDroppedItems lays them on the ground where each
  // enemy stood once the end box closes, for the player to pick up.
  std::vector<game::battle::Drop> drops;
  // The stacks a defeat took (script_common.c: handleItemLoss).
  std::vector<game::inventory::Stack> itemsLost;
  // The resident that joined the city.
  std::optional<std::string> recruitJoined;
};

} // namespace dwe::session
