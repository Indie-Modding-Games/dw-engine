#pragma once

#include <CoreError.hpp>
#include <PartnerRoutines.hpp>
#include <ScreenHistory.hpp>
#include <SectionHost.hpp>
#include <SessionStoryProps.hpp>
#include <SessionSystem.hpp>
#include <StoryBattle.hpp>
#include <StorySceneRequests.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::session {

class BattleAdapter;
class CardShop;
class EvolutionAdapter;
class InventoryAdapter;
class StoryAdapter;

// The ruleset section of the story's battles, scenes and routines (rules/<id>/story_scenes.yaml).
inline constexpr std::string_view StoryScenesSection = "story_scenes";

// How a new game's story starts.
enum class NewGameChain : std::uint8_t {
  // As the original: the story's state clear but for the partner's raised trigger, and the field
  // starts on the first map at its exit (map.c: initializeMap), whose map-head section and step
  // cell run the opening (main.c: main, runMapHeadScript(0xCC)).
  Original,
  // The state data/new_game_story leaves and field/warps' start, without the opening.
  Seeded,
};

// The story improvements (engine improvements, each a game option) a story patch asks routine
// StoryImprovementRoutine about. The number is what the patch writes to the operand variable.
enum class StoryImprovement : std::uint8_t {
  // Angemon's event also starts on the Ice Sanctuary ground floor's corridor band, whatever way
  // the player came in (story/patches/angemon_zone_093.lua; option angemon_event_zone, on by
  // default).
  AngemonZone = 1,
  // Whamon waits in the water by its confirm cell at the Secret Beach Cave before the Ogremon
  // event (story/patches/whamon_water_136.lua; option whamon_in_water, on by default).
  WhamonInWater = 2,
  // The farm's stalls sell in any amount through the shop's amount box (story/patches/
  // meat_farm_207.lua; option bulk_trades, on by default).
  BulkTrades = 3,
  // The keepers of the card shops open the menu of packs (story/patches/card_market_*.lua): on with
  // the option card_shop and the card pack (CardMarket::active), whatever setImprovement says.
  CardMarket = 4,
  // The places and events an expansion adds to the original's maps: off while the options that
  // change the original's rules are all on their classic side (apps/game: keepsOriginalContent).
  Additions = 5,
  // The renewed drawings of the maps (option map_art on its retail side), for the ways into places
  // that exist only with them.
  MapArt = 6,
};

// The engine's routine a story patch calls with an improvement's number in the operand variable
// (254): it answers there 1 when the improvement is on, 0 when it is off or unknown.
inline constexpr std::int64_t StoryImprovementRoutine = 261;
// The engine's routine that writes to the operand variable the arrival section a map change left
// to run after the map's entry section (game::story::StoryRunner::arrivalAhead), NoArrivalSection
// (0xFF) when none: a patched entry section tells a ride in from a walk in.
inline constexpr std::int64_t ArrivalSectionRoutine = 262;
// Takes the dug dirt pile away for good (story/patches/dirt_pile_029.lua).
inline constexpr std::int64_t DirtPileGoneRoutine = 263;
// Opens the shop section's stall the operand variable names (ShopStall) and waits until it closes.
inline constexpr std::int64_t StallRoutine = 264;
// The card dispenser (story/patches/card_duel_219.lua): the operand variable names the mode
// (CardDuelMode); the duel's answer goes to the card_duel rules' result variable.
inline constexpr std::int64_t CardDuelRoutine = 265;
// Opens the shop of card packs whose number the operand variable holds
// (rules/<id>/card_market.yaml) and waits until it closes; goes on at once while the shops sell no
// packs.
inline constexpr std::int64_t CardMarketRoutine = 267;
// A character of the story who takes duel cards, by the number of its script in the operand
// variable (rules/<id>/card_market.yaml, collectors). The first answers there what the player can
// hand in (CollectorOffer); the second takes the cards and gives the prize the rules name, and
// answers 1, or 0 when it took nothing.
inline constexpr std::int64_t CollectorOfferRoutine = 268;
inline constexpr std::int64_t CollectorTradeRoutine = 269;
// The ledge of the Great Canyon that gives way (story/patches/ledge_fall_043.lua and _042.lua): the
// operand variable names the moment (LedgeMoment).
inline constexpr std::int64_t LedgeFallRoutine = 270;
// Opens the island notebook and waits until the player closes it.
inline constexpr std::int64_t NotebookRoutine = 271;
// The shop of a script that names none: the app opens the one on the map, or the first.
inline constexpr std::int64_t UnnamedCardMarket = -1;
// Where the menu opens.
enum class CardMarketTab : std::uint8_t { Buy, Sell, Album };

// A sound of the story's scenes: the bank slot and the sound in it.
struct StorySceneSound {
  std::int64_t slot = 0;
  std::int64_t sound = 0;
};

// The egg box's sounds (doo2.c: DOO2_openEggBox, DOO2_tickEggInput): when it opens, when the egg
// moves and when the player takes one.
struct StoryEggBoxRules {
  StorySceneSound open;
  StorySceneSound move;
  StorySceneSound choose;
};

// The death the story plays (partner_impl.c: tickDeathCondition): a lost life or a death runs
// `section` of the map-head script with `clearedVariable` at 0, and the rebirth waits for its
// scene.
struct StoryDeathRules {
  std::uint16_t section = 0;
  std::int64_t clearedVariable = 0;
  StoryEggBoxRules eggBox;
};

// Routine 47 (script_common.c: lostAllLives): the reborn partner forgets moves, each with a box,
// the line `line` of MAPHEAD's section `linesSection`, which names the move in `moveVariable`;
// `countVariable` counts the boxes left.
struct StoryForgetMovesRules {
  std::int32_t linesSection = 0;
  std::int32_t line = 0;
  std::int64_t moveVariable = 0;
  std::int64_t countVariable = 0;
};

// The numbers of the story_scenes section.
// Where the field puts the player at a new game's start: a map by its number in the original.
struct NewGameStart {
  std::int32_t map = 0;
  std::int32_t exit = 0;
};

// The ending's save (main_menu.c: gameClearSave): the versus registry's record it fills with the
// partner's name, stats and discipline as another species with its own techniques
// (awardMachinedramonData).
struct EndingGift {
  std::size_t slot = 0;
  std::string species;
  std::vector<std::string> techniques;
};

// Routine 56 (script_interp.c:1787) splits the shops' tally into a high byte (tally >> 8) and a low
// byte: the scripts read the high one.
inline constexpr int ShopTallyHighShift = 8;

// The canyon shop's job (script 49, sections 0x51 and 0x52; the customers, scripts 199 to 202):
// what the shop job's progress bar (an engine improvement) reads. The ending pays by the tally's
// high byte (variable 243): below `betterPayFrom` the lowest pay, from it the better one, from
// `joinsFrom` the shopkeeper joins the city.
struct ShopJobRules {
  std::string map;
  std::int64_t customersVariable = 0;
  std::int64_t customers = 0;
  std::int64_t betterPayFrom = 0;
  std::int64_t joinsFrom = 0;

  // The tally whose high byte is `highByte`: where a pay starts.
  [[nodiscard]] std::int64_t tallyFrom(std::int64_t highByte) const {
    return highByte << ShopTallyHighShift;
  }
};

struct StoryScenesRules {
  game::story::StoryBattleRules battle;
  game::story::PartnerRoutineRules partner;
  game::story::ScreenHistoryRules screens;
  // The variable most routines read their operand from (pstat 254), and the one the shop tally's
  // high and low bytes go to and come from (pstats 243 and 244).
  std::int64_t operandVariable = 0;
  std::int64_t tallyHighVariable = 0;
  std::int64_t tallyLowVariable = 0;
  // The operand that names no item, and how many of the item routines 12 and 13 take.
  std::int64_t noItem = 0;
  std::int32_t removeOneCount = 0;
  std::int32_t removeAllCount = 0;
  // The trigger that turns the shop into the recycle shop and the card shop into its sale; the one
  // that turns the card shop from a pack into its buy menu.
  std::int64_t sellingTrigger = 0;
  std::int64_t buyingCardsTrigger = 0;
  // The recruits: trigger first + species, for `count` species.
  std::int64_t firstRecruitTrigger = 0;
  std::int64_t recruitCount = 0;
  NewGameChain newGameChain = NewGameChain::Seeded;
  std::int32_t newGameMap = 0;
  std::int32_t newGameExit = 0;
  // Without it, the session gives the partner its new form at once and no script runs.
  std::optional<StoryDeathRules> death;
  // Without it, routine 47 goes on at once and the partner keeps its moves.
  std::optional<StoryForgetMovesRules> forgetMoves;
  // Without it, the ending's save gives no record.
  std::optional<EndingGift> ending;
  // Without it, no shop job shows a progress bar.
  std::optional<ShopJobRules> shopJob;
};

core::Result<StoryScenesRules> readStoryScenesRules(const ruleset::Section& section);

struct StoryScenesDesc {
  StoryAdapter* story = nullptr;
  EvolutionAdapter* evolution = nullptr;
  InventoryAdapter* inventory = nullptr;
  BattleAdapter* battle = nullptr;
  // The card shop whose pack routine 14 draws (rollCardPack); without it the pack is over at once.
  CardShop* cardShop = nullptr;
};

struct StoryScenesContext;
class TournamentAdapter;
class ShopJobAdapter;
class CardDuelAdapter;
class CardMarket;

// What the app sets on the scenes before play: the new game's chain, the systems made after the
// scenes and the improvements turned off.
struct StorySceneSetup {
  // How a new game starts instead of the section's chain (--new-game-chain, an autotest route's
  // new_game); call it before the session reads its rules.
  void setNewGameChain(std::optional<NewGameChain> chain) { chainOverride = chain; }
  // The tournaments routine 22 gives the medal of (created after the scenes); without it the
  // routine goes on at once.
  void attachTournament(TournamentAdapter* adapter) { tournament = adapter; }
  // The improved shop job the engine's shop routines play (shop_job_adapter.hpp); it must outlive
  // the scenes.
  void attachShopJob(ShopJobAdapter* adapter) { shopJob = adapter; }
  // The card duels routine 265 opens; without them it answers that there is no card pack.
  void attachCardDuel(CardDuelAdapter* adapter) { cardDuel = adapter; }
  // The card packs routine 267 sells; without them it goes on.
  void attachCardMarket(CardMarket* shops) { cardMarket = shops; }
  // Turns a story improvement on or off (the game options); every one is on until told.
  void setImprovement(StoryImprovement improvement, bool on) {
    if (on) {
      improvementsOff.erase(improvement);
    } else {
      improvementsOff.insert(improvement);
    }
  }

  std::optional<NewGameChain> chainOverride;
  TournamentAdapter* tournament = nullptr;
  ShopJobAdapter* shopJob = nullptr;
  CardDuelAdapter* cardDuel = nullptr;
  CardMarket* cardMarket = nullptr;
  // The story improvements turned off; the others are on.
  std::set<StoryImprovement> improvementsOff;
};

// The story's battles, partner scenes and routines (S6): it publishes start_battle,
// call_partner_routine and call_routine in the story's script VM and registers the routines, and
// it is the app's side of them: the battles, screens and scenes the story asks for wait in queues
// the app takes (StorySceneRequests), and the app reports when each is over. It ticks before the
// story, so what the app reported is seen by the story the same tick.
class StoryScenes final : public SessionSystem {
public:
  explicit StoryScenes(StoryScenesDesc desc);
  ~StoryScenes() override;

  [[nodiscard]] ruleset::SectionChecks sectionChecks() const override;
  // Reads the section and tells the story how a new game starts.
  core::Result<void> readRules(const ruleset::Ruleset& rules) override;
  // The previous screen a fled battle goes back to, saved as the original saves it.
  core::Result<void> addSaveSections(game::save::SaveSections& sections) override;
  core::Result<void> startNewGame(GameSession& session) override;
  void tick(GameSession& session, const ruleset::ClockAdvance& advance) override;
  // A lost life or a death waits for the death section (rules.death).
  void routePartnerEvent(GameSession& session, const game::partner::PartnerEvent& event) override;

  // What the app sets before play.
  [[nodiscard]] StorySceneSetup& setup();
  // What the story asks the app to play and what the app answers.
  [[nodiscard]] StorySceneRequests& requests();
  // The screen the story waits for is closed; with `jump`, the script goes on at that section
  // instead of after its call_routine (tickBirdraTransport's state 5 moves the script pointer).
  void screenClosed(std::optional<game::story::SectionRef> jump = std::nullopt);
  // What the mist of the field's `screen` draws this frame (story_props.hpp: mistThisFrame): its
  // drawing reads the story's triggers and clears the mist's palettes as the original's renderMist
  // does, once a frame drawn. Nothing off the mist screens, unless `marked` (the map's entry says
  // `mist`).
  [[nodiscard]] std::optional<MistLook> mistOn(std::int32_t screen, bool marked = false);
  void partnerSceneFinished();
  // Whether the story plays the lost lives, the deaths and the rebirths as partner scenes; the app
  // then plays them when the story asks, not when the partner's events come.
  [[nodiscard]] bool playsDeath() const;

  // What the original keeps of the screens and the battles (map.c, script_interp.c), and where a
  // new game starts.
  [[nodiscard]] game::story::ScreenHistory& screens();
  [[nodiscard]] const game::story::BattleCounters& battleCounters() const;
  [[nodiscard]] game::story::SceneSync& sceneSync();
  [[nodiscard]] const StoryScenesRules& rules() const;
  // Where the field starts a new game when the original chain runs, nothing when the field's own
  // start does (seeded, or no story_scenes section).
  [[nodiscard]] std::optional<NewGameStart> newGameStart() const;

private:
  std::unique_ptr<StoryScenesContext> context_;
};

} // namespace dwe::session
