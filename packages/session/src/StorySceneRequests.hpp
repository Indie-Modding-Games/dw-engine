#pragma once

#include <PartnerRoutines.hpp>
#include <SectionHost.hpp>
#include <SessionStoryProps.hpp>
#include <StoryBattle.hpp>
#include <StoryRoutines.hpp>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>

namespace dwe::session {

// The menus and the scenes the story's routines open on the app's screens (script_common.c and
// the SHOP, DGET and DOO2 overlays). Neutral names; the comments give the original's.
enum class StoryScreen : std::uint8_t {
  DiscardItem,        // routine 0, openDiscardItem
  MeritShop,          // routine 1, openMeritShop
  TradeShop,          // routine 2, the item trader's shop (openMojyamonShop)
  BirdTransport,      // routine 10, the bird transport (tickBirdraTransport)
  Tournament,         // routine 6, scriptStartTournament
  Shop,               // routine 8, openShop
  RecycleShop,        // routine 8 while the selling trigger is set, openRecycleShop
  Jukebox,            // routine 9, openJukebox
  ItemKeeper,         // routine 11, tickItemKeeper
  CardBuy,            // routine 14 while the card-buying trigger is set, openBuyCardMenu
  CardSell,           // routine 14 while the selling trigger is set, openSellCardMenu
  TournamentSchedule, // routine 18, initTournamentSchedule
  TournamentMedal,    // routine 22, scriptCheckTournamentMedal
  EggBox,             // routine 29, DOO2_openEggBox and DOO2_tickEggInput
  MoneyBox,           // routine 15, createShopBitsBox(1): shown over the talk, not waited for
  SmokeEffect,        // routine 38, createNinjamonEffect: shown, not waited for
  CloseTextBox,       // routine 16, triggerBoxCloseFlag(2): the second text box closes
  EndAnimationLoop,   // routine 55, setLoopCountToOne: the entity's animation plays once more
  ObjectAnimation,    // routine 21, resetMapObjectAnimation(pstat 247, pstat 248)
  NewGameMenu,        // routine 32, newGameStateMachine: the opening's questions and the names
  SaveMenu,           // routine 48, tickSaveMachine
  ClearSave,          // routine 54, gameClearSave and scriptTickMainMenu: the ending's save
  GymLibrary,         // routine 39, loadTrainingLibrary: the next course is not complete yet
  GymCourse,          // routine 7, the gym course pstat 254 picks, waited for to its end
  CardPacks,          // routine 14's pack with the bulk purchase on: how many packs, then the cards
  ShopHaggle,         // engine routine 259: the improved shop job's counter, one turn (shop_job)
  Stall,              // engine routine 264: a stall of the shop section, waited for
  CardDuel, // engine routine 265: the card dispenser's duel or deck (card_duel), waited for
  // Engine routine 267 (the shop's number first), or routine 14 with the packs on
  // (UnnamedCardMarket first, then the CardMarketTab): the shop of card packs (card_market), waited
  // for.
  CardMarket,
  Notebook, // engine routine 271: the island notebook, waited for
};

// A screen a routine asks the app for. `waits`: the script waits until the app closes it.
struct StoryScreenRequest {
  StoryScreen screen = StoryScreen::DiscardItem;
  std::int64_t routine = 0;
  // The routine's operands (the operand variable, or two for the object animation).
  std::int64_t first = 0;
  std::int64_t second = 0;
  bool waits = false;
};

// A scene of call_partner_routine the app plays: the evolutions the session runs itself.
struct PartnerSceneRequest {
  game::story::PartnerScene scene = game::story::PartnerScene::Toilet;
};

// What the story's scenes ask the app to play (battles, screens, partner scenes and props, each
// taken once and in order) and what the app answers.
struct StorySceneRequests {
  // The battle the story asks for, once.
  [[nodiscard]] std::optional<game::story::ScriptedBattle> takeBattleRequest();
  // The battle and its end box are over.
  void battleFinished(game::story::BattleOutcome outcome);
  [[nodiscard]] std::optional<StoryScreenRequest> takeScreenRequest();
  // What the story puts on the field (story_props.hpp), in order, each once.
  [[nodiscard]] std::optional<StoryPropRequest> takePropRequest();
  [[nodiscard]] std::optional<PartnerSceneRequest> takePartnerScene();
  // Whether routine 53 ended the game since the last call: the app closes it, plays the ending
  // movie and goes back to the title (main.c: main, MAIN_STATE 3).
  [[nodiscard]] bool takeGameEnded();
  // The egg the player took in the egg box, by its place in the rebirth's babies; the rebirth's
  // scene gives it to the partner.
  void chooseEgg(std::size_t chosen);
  // Asks the app for a screen; a waited one holds the script until the app closes it.
  game::story::RoutineStart openScreen(StoryScreenRequest request);

  std::optional<game::story::ScriptedBattle> battleRequest;
  std::optional<game::story::BattleOutcome> battleOutcome;
  std::deque<StoryScreenRequest> screenRequests;
  // A waited screen is open, and the section the script goes on at once it closes.
  bool screenOpen = false;
  std::optional<game::story::SectionRef> screenJump;
  std::optional<PartnerSceneRequest> partnerScene;
  std::deque<StoryPropRequest> propRequests;
  bool gameEnded = false;
  std::optional<std::size_t> egg;
};

} // namespace dwe::session
