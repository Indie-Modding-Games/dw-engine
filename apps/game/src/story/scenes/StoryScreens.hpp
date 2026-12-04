#pragma once

#include <BirdTransportPort.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/session/battle_adapter.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/item_keeper.hpp>
#include <dwe/session/shop_counter.hpp>
#include <dwe/session/tournament_adapter.hpp>

namespace dwe::app {

class BossArrivalScene;
class CardShopScreen;
class CurlingScreen;
class DeathScene;
class DiscardScreen;
class EggBoxScreen;
class EndingScene;
class GymScreen;
class JukeboxScreen;
class MeritShopScreen;
class MoneyBoxScreen;
class SaveMachine;
class ShopHaggleScreen;
class TournamentBracketScreen;
class TournamentMatchScreen;
class TournamentScheduleScreen;
class TradeScreen;

// The partner scenes the story waits on: the lost lives, deaths and rebirths, the stones game
// (call_partner_routine 1), the final boss's arrival (partner routine 8) and the player's last
// scene (call_partner_routine 6, which routine 53 starts).
struct StoryPartnerScreens {
  DeathScene* death = nullptr;
  CurlingScreen* curling = nullptr;
  BossArrivalScene* boss = nullptr;
  EndingScene* ending = nullptr;
};

// The screens the story's call_routines open (StorySceneGlue::attach); null ones close at once.
struct StoryScreens {
  // The shop (Shop), the item keeper (ItemKeeper) and the gym (GymLibrary and GymCourse).
  session::ShopCounter* shop = nullptr;
  session::ItemKeeper* itemKeeper = nullptr;
  GymScreen* gym = nullptr;
  // The tournaments the story's Tournament screen plays (call_routine 6), the bracket shown before
  // each match and what a cup match shows (StoryTournament::attachMatch).
  session::TournamentAdapter* tournament = nullptr;
  session::GameSession* session = nullptr;
  TournamentBracketScreen* bracket = nullptr;
  TournamentMatchScreen* match = nullptr;
  const session::BattleAdapter* battle = nullptr;
  const assets::DigimonTable* species = nullptr;
  EggBoxScreen* eggBox = nullptr;
  ShopHaggleScreen* shopHaggle = nullptr;
  // The item menu (DiscardItem, call_routine 0), the jukebox (call_routine 9), the tournaments'
  // registration (TournamentSchedule, call_routine 18) and the item trader (TradeShop,
  // call_routine 2).
  DiscardScreen* discard = nullptr;
  JukeboxScreen* jukebox = nullptr;
  TournamentScheduleScreen* schedule = nullptr;
  TradeScreen* trade = nullptr;
  // The card shop's menus (CardBuy and CardSell, call_routine 14), the merit exchange
  // (call_routine 1) and the money box (MoneyBox and its CloseTextBox, call_routines 15 and 16).
  CardShopScreen* cardShop = nullptr;
  MeritShopScreen* meritShop = nullptr;
  MoneyBoxScreen* moneyBox = nullptr;
  // The save machine the story's SaveMenu screen opens (call_routine 48).
  SaveMachine* saveMachine = nullptr;
  StoryPartnerScreens partners;
};

} // namespace dwe::app
