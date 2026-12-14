#pragma once

#include <MapDocument.hpp>
#include <SaveAutosave.hpp>
#include <SaveSlots.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace dwe::session {

// The tamer's record the story reads and changes (script_value.c: getStatsPointer MERIT,
// BATTLES_STARTED, BATTLES_FLED, TOURNAMENTS_WON, TOURNAMENT_WINS, TOURNAMENTS_LOST).
struct TamerRecord {
  std::int32_t merit = 0;
  std::int32_t startedBattles = 0;
  std::int32_t fledBattles = 0;
  std::int32_t tournamentsWon = 0;
  std::int32_t tournamentWins = 0;
  std::int32_t tournamentsLost = 0;

  friend bool operator==(const TamerRecord&, const TamerRecord&) = default;
};

// The most partners the player counts as raised; the count stays there (partner_impl.c:804).
inline constexpr std::int32_t MaxRaisedCount = 99;

// The longest a save waits for a care scene or a lost battle's wake to end
// (GameSession::savesWait), in real seconds of the wait: far more than either lasts, so only one
// that never ends reaches it.
inline constexpr double SaveWaitLimitSeconds = 60.0;

// Which way a tamer level change the field announces went (tamer.c: TAMER_LEVELS_AWARDED).
enum class TamerLevelChange : std::uint8_t { Up, Down };

// The tamer as far as the session keeps it until a tamer system exists.
// The tamer's look: a part id (data/tamer_looks) per slot; a slot left out wears the base model's.
using TamerLook = std::map<std::string, std::string, std::less<>>;

struct TamerState {
  std::int32_t level = 0;
  // The partners raised, the first one included (raisedCount): a new game starts it
  // at 1 (main_menu.c: initializeDefaultSavegame) and each reborn partner adds one, up to
  // MaxRaisedCount (partner_impl.c: initializeReincarnatedPartner).
  std::int32_t raised = 1;
  TamerRecord record{};
  TamerLook look{};

  friend bool operator==(const TamerState&, const TamerState&) = default;
};

// What the new game's opening asked (main.c: newGameScene): the partner the answers picked and the
// names typed. Empty texts keep the ruleset's partner and leave the names unset.
struct NewGameChoice {
  std::string partner;
  std::string tamerName;
  std::string partnerName;
  // The look picked for the new game; empty keeps the base tamer (or a New Game+'s carried look).
  TamerLook look{};

  friend bool operator==(const NewGameChoice&, const NewGameChoice&) = default;
};

// The names the player gave, as the save's summary keeps them (SaveSummary::tamer and nickname);
// empty until given.
struct PlayerNames {
  std::string tamer;
  std::string partner;
};

// Where the player is: the map and the place on it, as a save keeps it, and where the partner
// stands (main_menu.c: writeSavegame keeps both); no partner place in a save from before it was
// kept.
struct FieldPlace {
  std::string map;
  assets::SpawnPoint spawn;
  std::optional<assets::SpawnPoint> partner;
  // The map's NPC slots a battle took off this visit (game::field::FieldNpcs::goneUntilReload):
  // a load keeps them off, as if the game had never left the map. Empty in a save from before.
  std::vector<std::size_t> goneNpcs;
};

// An autosave the session wrote, and why: its reasons in the order they were first asked. The slot
// is nothing when the autosave was skipped: the playthrough has no slot and every slot holds
// another game.
struct Autosave {
  std::optional<game::save::SlotId> slot;
  std::vector<game::save::AutosaveReason> reasons;

  friend bool operator==(const Autosave&, const Autosave&) = default;
};

} // namespace dwe::session
