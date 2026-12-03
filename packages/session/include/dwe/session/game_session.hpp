#pragma once

#include <dwe/assets/map_document.hpp>
#include <dwe/assets/new_game_stats.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/game/modes/game_mode.hpp>
#include <dwe/game/partner/effects.hpp>
#include <dwe/game/partner/events.hpp>
#include <dwe/game/partner/partner.hpp>
#include <dwe/game/partner/species.hpp>
#include <dwe/game/randomizer/randomizer.hpp>
#include <dwe/game/save/autosave.hpp>
#include <dwe/game/save/save_file.hpp>
#include <dwe/game/save/slots.hpp>
#include <dwe/game/save/storage.hpp>
#include <dwe/game/story/story_ports.hpp>
#include <dwe/ruleset/game_clock.hpp>
#include <dwe/ruleset/random.hpp>
#include <dwe/ruleset/ruleset.hpp>
#include <dwe/ruleset/ruleset_store.hpp>
#include <dwe/session/game_hooks.hpp>
#include <dwe/session/partner_view.hpp>
#include <dwe/session/session_rules.hpp>
#include <dwe/session/session_system.hpp>
#include <dwe/session/shared_clock.hpp>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace dwe::audio {
class Audio;
}

namespace dwe::session {

class SessionMusic;
class SessionSound;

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
struct TamerState {
  std::int32_t level = 0;
  // The partners raised, the first one included (raisedCount): a new game starts it
  // at 1 (main_menu.c: initializeDefaultSavegame) and each reborn partner adds one, up to
  // MaxRaisedCount (partner_impl.c: initializeReincarnatedPartner).
  std::int32_t raised = 1;
  TamerRecord record{};

  friend bool operator==(const TamerState&, const TamerState&) = default;
};

// What the new game's opening asked (main.c: newGameScene): the partner the answers picked and the
// names typed. Empty texts keep the ruleset's partner and leave the names unset.
struct NewGameChoice {
  std::string partner;
  std::string tamerName;
  std::string partnerName;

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

// What a session is made from.
struct SessionDesc {
  // The mounted packs; they must outlive the session.
  const assets::VirtualFileSystem* files = nullptr;
  // The ruleset to load from the packs, unless `rules` gives one already loaded (dwe-sim, with its
  // --set values).
  std::string rulesetId{ruleset::OriginalRuleset};
  std::optional<ruleset::Ruleset> rules;
  // The game mode a new game plays (packages/game/modes); a loaded game plays its save's.
  std::string modeId{game::modes::DefaultMode};
  // The randomizer a new game plays with (apps/docs/modules/game/randomizer.md); a loaded game
  // plays its save's.
  game::randomizer::RunSettings randomizer{};
  // The battle system a new game plays (its mode's `battle`); a loaded game plays its save's.
  std::string battle{game::modes::DefaultBattle};
  // The partner species, when already read (dwe-sim shares one table between its runs, tests make
  // their own); otherwise read from the ruleset's digimon and raise tables.
  std::shared_ptr<const game::partner::SpeciesTable> species;
  // The seed of every random roll of the playthrough.
  std::uint64_t seed = 1;
  // Where the save slots are, or nullptr for a session that never saves (autosave requests are
  // dropped).
  game::save::SaveStorage* storage = nullptr;
  // The game version written in saves.
  std::string gameVersion;
  // The real date for the saves' created and updated times; the epoch when not given, so tests are
  // repeatable.
  std::function<std::chrono::sys_seconds()> wallClock;
  // Where the story's sounds and music play, or nullptr for a silent session (dwe-sim, tests); it
  // must outlive the session.
  audio::Audio* sound = nullptr;
  // The adapters of the systems besides the partner, in the order they tick.
  std::vector<std::unique_ptr<SessionSystem>> systems;
};

struct SessionState;
namespace sections {
struct SessionSerializers;
} // namespace sections

// One game session (apps/docs/modules/apps/session.md): the ruleset store, the game clock, the
// partner, the save and the systems that plug in, glued together, as the game and dwe-sim play it.
// Each tick it advances the clock (only while the field runs game time, at the clock's fast-forward
// speed), runs the partner's care and the systems, routes their events (autosaves, the tamer's
// level, rebirth, map changes) and writes a requested autosave. The field is the scene's: the
// session drives it through attachField.
class GameSession {
public:
  // Loads the ruleset with the checks of every system, the species and the save settings.
  static core::Result<std::unique_ptr<GameSession>> create(SessionDesc desc);

  GameSession(const GameSession&) = delete;
  GameSession& operator=(const GameSession&) = delete;
  GameSession(GameSession&&) = delete;
  GameSession& operator=(GameSession&&) = delete;
  ~GameSession();

  // Starts a new game from the ruleset's new_game section: the clock at its start, the partner, the
  // tamer; the opening's choice, when it ran, gives the partner and the names.
  core::Result<void> startNewGame(const NewGameChoice& choice = {});

  // Loads a slot (or its backup, for a damaged save), or a save already read, switching to its
  // ruleset if it is another one. The place it was saved at is in savedPlace() for whoever enters
  // the map.
  core::Result<void> load(game::save::SlotId slot, bool fromBackup = false);
  core::Result<void> loadFile(const game::save::SaveFile& file);

  // The playthrough as a save file: the loaded file's sections with every system's written over
  // them.
  [[nodiscard]] core::Result<game::save::SaveFile> saveFile() const;

  [[nodiscard]] std::optional<game::save::SavedSection> takeUnreadSection(std::string_view name);

  // Writes the playthrough to a slot at once. A manual slot becomes the playthrough's slot. Only
  // the sleep's own save writes during its care scene; every other save asks savesWait() first.
  core::Result<void> save(game::save::SlotId slot);

  // Whether a save must wait (a dwe safety rule, apps/docs/modules/apps/session.md): the field
  // holds the player for a care scene (a pile, the toilet, a praise or scold, feeding, the sleep),
  // whose state no save keeps, so a save written now would load with the scene gone and the
  // partner's care running at once; or the living partner has 0 HP, as a lost battle leaves it
  // until the death map's script gives the HP back (dg 212, section 0x48), so a save written now
  // would load a fainted partner with no script left to revive it. The original never saves there:
  // its save machine is a talk, which only the free player starts (tamer.c: checkMapInteraction in
  // tamerTickWalkingState), and it has no autosave. A requested autosave, the save command and the
  // save machine wait for the scene's end; after SaveWaitLimitSeconds of one wait they save anyway,
  // so no save waits forever.
  [[nodiscard]] bool savesWait() const;

  // The manual slot the playthrough saves and autosaves to
  // (apps/docs/architecture/save-and-load.md): the one it was loaded from or last saved to; loaded
  // from an old autosave, the one the autosave names; for a new game, nothing until it is saved or
  // autosaved (the first empty slot). Each save's summary keeps it.
  [[nodiscard]] const std::optional<game::save::SlotId>& homeSlot() const { return homeSlot_; }
  // When the playthrough started, which its every save keeps: it tells this playthrough's saves
  // from another's.
  [[nodiscard]] std::chrono::sys_seconds playthroughStarted() const { return file_.header.created; }
  // The save slots, to check one before writing it; nothing for a session that never saves.
  [[nodiscard]] const game::save::SaveSlots* slots() const { return slots_ ? &*slots_ : nullptr; }

  // Whether a game was started or loaded.
  [[nodiscard]] bool playing() const;

  // One tick of the game loop, of real seconds (the menu, which pauses the game, does not tick).
  void tick(double realSeconds);
  // A tick a screen of the player's own runs instead of the field (a shop, fishing, care).
  // On the co-op host the world's clock runs on; its partner lives it later (coop-training.md T9).
  void tickHeldPlayer(double realSeconds);
  // Counts play time, once per tick of the whole game while a game is played and not paused: the
  // field, the menus, the battles and the scenes alike (clock.c: tickPlaytime, the object addClock
  // adds next to the game clock). It stops at 999:59 (PLAYTIME_HOURS 999, minutes held at 59).
  void countPlayTime(double realSeconds);

  // The field of the scene: its game time drives the clock and its map changes route. It must stay
  // attached only while it lives.
  void attachField(const game::field::Field& field);
  void detachField();

  // Where the loaded save left the player, for entering its map; nothing for a new game.
  [[nodiscard]] const std::optional<FieldPlace>& savedPlace() const;

  // Where the player is now: on the attached field's map, else where the loaded save left them.
  [[nodiscard]] std::optional<FieldPlace> currentPlace() const;

  // Whether the game was finished (the original's MAIN_STATE 2): the ending's save marks it and a
  // save made then keeps it, so loading it plays the after-ending movie (main.c: main) before the
  // field.
  [[nodiscard]] bool gameCleared() const;
  // gameClearSave: the game is finished, and saves continue on `continueMap` (the File City screen
  // of getFileCityTopMap) at the player's position, or on the current map without one.
  void markGameCleared(std::optional<std::string> continueMap);
  // The save machine and the sleep's save play on as a story game (openSaveMachine and
  // partnerTickSleep set MAIN_STATE 1).
  void resumeStory();

  // What the care rules and the systems see of the rest of the game now (the tamer busy in a map
  // change, how the partner feels about the map).
  [[nodiscard]] game::partner::CareContext careContext() const;

  // How the partner feels about the attached field's map, worked out when the map is entered, as
  // the original does on loading a map (map.c: loadMapSetup); neutral without a field.
  [[nodiscard]] game::partner::AreaResponse areaResponse() const { return area_; }

  [[nodiscard]] ruleset::RulesetStore& rules() { return store_; }
  [[nodiscard]] ruleset::GameClock& clock();
  [[nodiscard]] const ruleset::GameClock& clock() const;
  [[nodiscard]] const SessionRules& sessionRules() const;
  [[nodiscard]] const game::partner::PartnerRules& partnerRules() const;

  // The partner; only while playing().
  [[nodiscard]] game::partner::Partner& partner();
  [[nodiscard]] const game::partner::Partner& partner() const;
  // What the UI shows of the partner; only while playing().
  [[nodiscard]] PartnerView partnerView() const;
  [[nodiscard]] const TamerState& tamer() const;
  // The tamer's and the partner's names; a script renames them (call_routine 32).
  [[nodiscard]] const PlayerNames& names() const { return names_; }
  void setNames(PlayerNames names) { names_ = std::move(names); }

  // The random numbers of the systems besides the partner (an evolution's special roll, a chip's
  // tamer level, the items lost in a defeat), saved with the game. A new game starts them from the
  // seed.
  [[nodiscard]] ruleset::Random& random();

  // A tamer level change with its chance (tamer.c: addTamerLevel), kept within the tamer section's
  // limits.
  void addTamerLevel(std::int32_t chancePercent, std::int32_t amount);
  // The change addTamerLevel made that the field has not announced yet (tamer.c:
  // TAMER_LEVEL_AWARD_PENDING): only one that left the level within the limits before they were
  // applied. Not saved, as in the original.
  [[nodiscard]] const std::optional<TamerLevelChange>& tamerLevelAward() const {
    return tamerLevelAward_;
  }
  void clearTamerLevelAward() { tamerLevelAward_.reset(); }
  // A story order sets the tamer level (script_interp.c: scriptInstruction28to3F), kept within the
  // tamer section's limits.
  void setTamerLevel(std::int32_t level);
  // A story order changes the tamer's record (script_interp.c: scriptInstruction28to3F).
  void setTamerRecord(const TamerRecord& record);

  // The partner's events since the last call, of every tick and command, for the UI: a frame that
  // runs several ticks takes them all.
  [[nodiscard]] std::vector<game::partner::PartnerEvent> takePartnerEvents();

  // The player's commands to the partner, which route the events they cause.
  [[nodiscard]] bool refuses(const game::partner::ItemOffer& offer);
  void feed(const game::partner::FoodEffect& food);
  bool cure(const game::partner::CureEffect& cure);
  void scold();
  void praise();
  void useToilet();
  // The partner eats a pile of this size from the ground (partner_impl.c: handleEatingPoop).
  void eatPoop(std::int32_t pileSize);
  // The field's pile scene (partner.c: tickWildPoop): the pile with its care effects at the
  // squat, the tamer level at the end.
  void leaveWildPile();
  void finishWildPoop();
  // Puts the partner to bed; the clock jumps to its wake hour. Fails if it is not sleepy. sleep is
  // fallAsleep and then wakeUp; the sleep screen calls them apart, because the original saves
  // between them and runs the wake-up evolutions only once the screen faded back in (partner.c:
  // partnerTickSleep).
  core::Result<void> sleep(const game::partner::SleepContext& context);
  core::Result<void> fallAsleep(const game::partner::SleepContext& context);
  void wakeUp();
  // A co-op guest that ends its wait for the world's morning early: its partner keeps only the
  // part of the night's rest the world's clock ran (sleepRegen heals by the hours slept). Until
  // that morning it may go back to bed: fallAsleep then gives back the rest of the night still
  // ahead, without living the night's hours twice (#454).
  void wakeEarly();
  // Whether the partner can go to bed now: sleepy, or a guest's night cut short still runs.
  [[nodiscard]] bool canSleep() const;
  // A training session's award. In co-op its hour is the partner's own and the world's clock stays
  // (TrainingRequest::sharedClock).
  core::Result<game::partner::TrainingResult> train(const game::partner::TrainingRequest& request);

  // Co-op (apps/docs/architecture/coop-training.md), an engine addition: who keeps this game's
  // clock; Own outside co-op, where nothing below changes anything.
  void shareClock(ClockShare share);
  [[nodiscard]] ClockShare clockShare() const { return clockShare_; }
  // Co-op free roam (#450): the host's own map change takes only its player, so the world's clock
  // runs on through it as through a script of its own.
  void setRoamsFree(bool free) { roamsFree_ = free; }
  // A guest: the host's clock as it heard it. Its own clock follows it from then on.
  void hearWorldClock(const WorldTime& time);
  // A guest's own clock is far past the world's (its partner slept): its sleep waits for the world.
  [[nodiscard]] bool aheadOfWorld() const;
  // How many real seconds such a guest still waits for the world; none while the world stands.
  [[nodiscard]] std::optional<double> secondsAheadOfWorld() const;
  // A guest's clock took the world's time in one step (it joined, went back or skipped hours) since
  // the last call: its time of day shows at once, with no fade.
  [[nodiscard]] bool takeWorldJump() { return std::exchange(worldJumped_, false); }
  // The host: its clock as the world's, to tell the guests.
  [[nodiscard]] WorldTime worldTime() const;
  // A training course holds its player and partner (tamerSetState(8)). In co-op the world's clock
  // runs on meanwhile; the course takes its partner's next hour, which the partner does not live
  // again on the world's clock (the lead, "Robust sessions" in coop-training.md). A course let go
  // without its award gives that hour back.
  void holdForCourse(bool held);
  [[nodiscard]] bool heldForCourse() const { return courseHeld_; }
  // Co-op: how many frames the partner has lived past the world's clock (0 alone).
  [[nodiscard]] std::int64_t partnerLeadFrames() const;
  // The lead in whole minutes, rounded up, as a player's game tells it.
  [[nodiscard]] std::int32_t partnerLeadMinutes() const;
  // The co-op host: the world's clock jumps `minutes` on the next tick (every player busy as a
  // session ended).
  void jumpWorld(std::int32_t minutes);

  // After a system's command changed the partner (an item, an evolution): routes the partner's
  // events and writes a requested autosave, as the session's own commands do.
  void afterSystemCommand();

  // Whether the player walks the field freely (tamer.c: tamerGetState() == 0): no map change, no
  // script or care scene holding them, and the field ran game time last tick. Always true without
  // a field.
  [[nodiscard]] bool playerFree() const;
  // Whether a story script ran at the end of the last tick (IS_SCRIPT_PAUSED == 0): the story
  // tells it each tick. The partner's death and sickness wait for the player free and no script.
  void setScriptRunning(bool running) { scriptRunning_ = running; }

  // Whether the story plays the death and asks for the rebirth itself (StoryScenes); otherwise a
  // dead partner is reborn at once.
  void setRebirthByStory(bool byStory) { rebirthByStory_ = byStory; }
  // Gives the dead partner its new form; `egg` is the egg box's (Partner::rebirth). The events are
  // routed with the session's next ones.
  void rebirthPartner(std::optional<std::size_t> egg = std::nullopt);

  // Asks for an autosave; the save module keeps one request and the ruleset decides which reasons
  // count.
  void requestAutosave(game::save::AutosaveReason reason);
  // The autosave written (or skipped) since the last call, for the HUD and the autotests.
  [[nodiscard]] std::optional<Autosave> takeAutosaved();
  // How many saves this session wrote, by hand or autosaved: what tells the game to show its save
  // indicator, whoever saved.
  [[nodiscard]] std::uint64_t savesWritten() const { return savesWritten_; }
  // How many autosaves were skipped because no slot was free (Autosave::slot): the save indicator
  // says so instead of "Saving".
  [[nodiscard]] std::uint64_t autosavesSkipped() const { return autosavesSkipped_; }
  // The player's autosave option (on by default): off, the session never autosaves and drops a
  // pending one; saves by hand are unchanged.
  void setAutosaveEnabled(bool enabled);
  [[nodiscard]] bool autosaveEnabled() const { return autosave_ && autosave_->enabled(); }

  // The play time counted (countPlayTime), as the save's header and the player page show it.
  [[nodiscard]] double playSeconds() const { return playSeconds_; }
  [[nodiscard]] std::uint64_t seed() const { return seed_; }
  // The game mode the playthrough plays: the new game's (SessionDesc::modeId) or the loaded save's.
  [[nodiscard]] const std::string& mode() const;
  // The run's randomizer: inactive unless the new game turned options on, or the save has them.
  [[nodiscard]] const game::randomizer::Randomizer& randomizer() const;
  // The species of the partner's raise rows, by id: what a randomized run picks wild enemies from.
  [[nodiscard]] std::vector<std::string> roster() const;
  // ClassicBattle or FolderBattle; the next battle plays the one set.
  [[nodiscard]] const std::string& battleSystem() const;
  core::Result<void> setBattleSystem(std::string_view battle);
  // The game events mods handle (game_hooks.hpp); they fire once ModScripts bound them.
  [[nodiscard]] GameHooks& hooks() { return hooks_; }
  // The story's sound slots, or nullptr for a silent session.
  [[nodiscard]] game::story::SoundPort* sound();
  // The music: the story's, the clock's and the battles', or nullptr for a silent session.
  [[nodiscard]] SessionMusic* music();
  // A scene's sound bank in slot 8 instead of the map's, until nothing gives it back
  // (SessionSound::useSceneBank); nothing happens in a silent session.
  void useSceneSounds(std::optional<std::int32_t> soundId);
  // Slot 3 or 4 keeps the banks of `species` instead of the partner's, or follows the partner
  // again (SessionSound::keepPartnerBank); nothing happens in a silent session.
  void keepPartnerSounds(std::int64_t slot, std::optional<std::string> species);
  // The battle bank in slot 8 from a battle's start; at its end a won one gives slot 8 back to the
  // map's bank and a fled or lost one keeps the battle's (SessionSound::startBattleBank,
  // endBattleBank); nothing happens in a silent session.
  void startBattleSounds();
  void endBattleSounds(bool won);
  // The vball entry of the original's species number `type` in one of slots 5 to 7
  // (SessionSound::useSpeciesBank); nothing happens in a silent session.
  void useSpeciesSounds(std::int64_t slot, std::int32_t type);
  // The enemies' species banks in slots 5 to 7, in the battle's order
  // (SessionSound::useEnemyBanks); nothing happens in a silent session.
  void useEnemySounds(std::span<const std::string> species);
  // A co-op battle's allies' species banks (SessionSound::useAllyBanks); nothing happens in a
  // silent session.
  void useAllySounds(std::span<const std::string> species);
  // Slot 4 (and 3) keeps `species`' banks instead of the partner's while a co-op guest's partner
  // fights for it (SessionSound::keepPartnerBank); none follows the partner again.
  void keepPartnerSounds(std::optional<std::string> species);

private:
  GameSession(SessionDesc desc, ruleset::RulesetStore store);

  core::Result<void> setUp();
  core::Result<void> readRules();
  // The partner's stats at the start: the extracted ones, or the ruleset's when the packs have
  // none.
  [[nodiscard]] game::partner::PartnerStats startingStats(const NewGameRules& start) const;
  // The species of the partner's own raise rows that are rookies, by id: the randomized starters.
  [[nodiscard]] std::vector<std::string> rookies() const;
  void followRules();
  core::Result<void> registerSaveSections();
  void advanceGameTime(double realSeconds);
  // Held by a script of its own (a talk, the gym's menu), not by a map change (which holds all).
  [[nodiscard]] bool heldByOwnScript() const;
  [[nodiscard]] bool hostHeldByOwnScript() const;
  [[nodiscard]] bool heldByOwnMapChange() const;
  // The co-op host's world clock runs while its own player is held; its partner stands.
  void runWorldPastHeldPlayer(double realSeconds);
  // The partner of a player its own script held lives the time it stood: whole hours as a time
  // skip, the rest frame by frame. Returns what the clock crossed in those frames.
  ruleset::ClockAdvance liveStoodTime();
  // A guest's step after the world's clock; the partner's skipped hours, when the world skipped
  // some, are paid here.
  ruleset::ClockAdvance followWorld(double realSeconds);
  // The part of `advance` the partner has not lived yet (a guest that went back to the world's time
  // already lived some of it).
  [[nodiscard]] ruleset::ClockAdvance unlived(const ruleset::ClockAdvance& advance) const;
  // The world's midnights in the frames its partner did not live (`advance` less `care`) still
  // start its days, once.
  void startSkippedDays(const ruleset::ClockAdvance& advance, const ruleset::ClockAdvance& care);
  [[nodiscard]] std::int64_t framesPerHour() const;
  void followMap();
  // How the partner feels about the attached field's map now.
  [[nodiscard]] game::partner::AreaResponse areaOfFieldMap() const;
  void routePartnerEvents();
  void routePartnerEvent(const game::partner::PartnerEvent& event);
  void changeTamerLevel(std::int32_t change);
  void advanceAutosaveWindow(double realSeconds);
  // Whether saves wait now, before the wait limit (savesWait).
  [[nodiscard]] bool savesHeld() const;
  // Counts how long saves have waited for the current care scene or wake.
  void followSaveHold(double realSeconds);
  void writeRequestedAutosave();
  // The slot an autosave writes: the playthrough's own while it still holds this playthrough (or
  // its file is gone), else the first empty slot, which becomes the playthrough's; nothing when no
  // slot is free, as an autosave never writes over another game.
  [[nodiscard]] std::optional<game::save::SlotId> autosaveSlot() const;
  // What every command of the player does after it: route the partner's events and write a
  // requested autosave.
  void afterCommand();
  // The praise or scold about to happen, with the partner's values before it.
  [[nodiscard]] PraiseOrScold praiseOrScold(bool scolded) const;
  void afterPraiseOrScold(const PraiseOrScold& event);
  [[nodiscard]] game::save::SaveHeader headerNow() const;
  [[nodiscard]] std::chrono::sys_seconds now() const;

  SessionDesc desc_;
  ruleset::RulesetStore store_;
  std::uint64_t rulesRevision_ = 0;
  std::uint64_t seed_;
  std::unique_ptr<SessionState> state_;
  std::shared_ptr<const game::partner::SpeciesTable> species_;
  // The stats the new-game script sets (data/new_game_stats), when the packs have them;
  // new_game.stats otherwise.
  std::optional<assets::NewGameStatsTable> newGameStats_;
  std::optional<game::save::SaveSlots> slots_;
  std::optional<game::save::AutosaveRequests> autosave_;
  std::optional<Autosave> autosaved_;
  std::unique_ptr<sections::SessionSerializers> serializers_;
  game::save::SaveSections sections_;
  game::save::SaveFile file_;
  std::optional<game::save::SlotId> homeSlot_;
  std::optional<TamerLevelChange> tamerLevelAward_;
  std::vector<game::partner::PartnerEvent> partnerEvents_;
  bool rebirthByStory_ = false;
  bool scriptRunning_ = false;
  std::string lastMap_;
  std::unique_ptr<SessionSound> sound_;
  std::unique_ptr<SessionMusic> music_;
  GameHooks hooks_;
  game::partner::AreaResponse area_ = game::partner::AreaResponse::Neutral;
  double playSeconds_ = 0.0;
  // Real seconds saves have waited for the current care scene or wake; 0 when they do not wait.
  double saveHeldSeconds_ = 0.0;
  // Whether the pending autosave already logged that it waits.
  bool autosaveWaitLogged_ = false;
  std::uint64_t savesWritten_ = 0;
  std::uint64_t autosavesSkipped_ = 0;
  PlayerNames names_;
  ClockShare clockShare_ = ClockShare::Own;
  bool roamsFree_ = false;
  WorldClockFollower follower_;
  bool courseHeld_ = false;
  // Whether the clock ran on the last tick (the world's, told to the guests on the host).
  bool clockRan_ = false;
  // A guest's partner lived up to this frame of the clock: a guest that went back to the world's
  // time does not live those frames again.
  std::int64_t livedUntil_ = 0;
  // The world's midnights up to this frame gave their day already (lived, slept or skipped).
  std::int64_t daysUntil_ = 0;
  // The lead before the running course took its hour, and whether its award was counted.
  std::optional<std::int64_t> courseFrom_;
  bool courseAwarded_ = false;
  std::int64_t jumpFrames_ = 0;
  bool followedWorld_ = false;
  bool worldJumped_ = false;
  // The co-op host: the frames the world's clock ran while a script or a screen of its own held its
  // player, which its partner has not lived yet.
  std::int64_t stoodFrames_ = 0;
  // A co-op guest's night, from its sleep to its partner's morning, and the rest it gave.
  struct GuestNight {
    std::int64_t start = 0;
    std::int64_t morning = 0;
    std::int32_t hp = 0;
    std::int32_t mp = 0;
    std::int32_t tiredness = 0;
  };
  std::optional<GuestNight> guestNight_;
  // The rest a guest woken early did not sleep: `start` is the world's frame it woke at.
  std::optional<GuestNight> brokenNight_;
  [[nodiscard]] bool resumesNight() const;
  void resumeNight();
};

} // namespace dwe::session
