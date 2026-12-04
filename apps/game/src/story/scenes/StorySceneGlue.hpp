#pragma once

#include <BirdTransportPort.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/session/story_scenes.hpp>

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "battle/screen/BattleScreen.hpp"
#include "boss_arrival_scene.hpp"
#include "care/feeding/EggBoxScreen.hpp"
#include "coop/trades/TradeScreen.hpp"
#include "curling/match/CurlingScreen.hpp"
#include "death/death/DeathScene.hpp"
#include "ending_scene.hpp"
#include "field_scene.hpp"
#include "inventory/bag/DiscardScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "money_box_screen.hpp"
#include "play/PlayEvents.hpp"
#include "save/machine/SaveMachine.hpp"
#include "shop/shops/CardShopScreen.hpp"
#include "shop/shops/MeritShopScreen.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "story_gym.hpp"
#include "story_item_keeper.hpp"
#include "story_naming.hpp"
#include "story_shop.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"
#include "tournament/medals/StoryTournament.hpp"

namespace dwe::render {
class MapDepthLayers;
} // namespace dwe::render

namespace dwe::app {

// Story routine 21 (overworld.c: resetMapObjectAnimation): `count` map objects from `first` start
// their sprite animations over from the first frame.
void restartObjectAnimations(render::MapDepthLayers& layers, std::int64_t first,
                             std::int64_t count);

// The app's side of the story's scenes (session::StoryScenes): it starts the battles the story
// asks for on the battle screen and reports their outcome; the menus and the partner's scenes the
// app has no screen for yet close at once, logged.
class StorySceneGlue {
public:
  void update(session::StoryScenes& scenes, BattleScreen& battle,
              const assets::DigimonTable* species, FieldScene& scene);
  // A partner scene's end, kept until the next update reads it while the story waits on it.
  void onEvent(const PartnerSceneEnded& event);
  // The shop the story's Shop screen opens.
  void attachShop(session::ShopCounter* shop) { shop_.attach(shop); }
  // The item keeper the story's ItemKeeper screen opens.
  void attachItemKeeper(session::ItemKeeper* keeper) { itemKeeper_.attach(keeper); }
  // The gym the story's GymLibrary and GymCourse screens run.
  void attachGym(GymScreen* gym) { gym_.attach(gym); }
  // The tournaments the story's Tournament screen plays (call_routine 6).
  void attachTournament(session::TournamentAdapter* tournament, session::GameSession* session) {
    tournament_.attach(tournament, session);
  }
  // The stones game the story's curling scene plays (call_partner_routine 1).
  void attachCurling(CurlingScreen* curling) { curling_ = curling; }
  // The final boss's arrival the story's partner routine 8 plays.
  void attachBossArrival(BossArrivalScene* boss) { boss_ = boss; }
  // The scenes the story's lost lives, deaths and rebirths play on, and the egg box between them.
  void attachDeath(DeathScene* death) { death_ = death; }
  // The player's last scene (call_partner_routine 6, which routine 53 starts).
  void attachEnding(EndingScene* ending) { ending_ = ending; }
  void attachEggBox(EggBoxScreen* eggBox) { eggBox_ = eggBox; }
  void attachShopHaggle(ShopHaggleScreen* haggle) { shopHaggle_ = haggle; }
  // The item menu the story's DiscardItem screen opens (call_routine 0).
  void attachDiscard(DiscardScreen* discard) { discard_ = discard; }
  // The jukebox the story's Jukebox screen opens (call_routine 9).
  void attachJukebox(JukeboxScreen* jukebox) { jukebox_ = jukebox; }
  // The tournaments' registration the story's TournamentSchedule screen opens (call_routine 18).
  void attachTournamentSchedule(TournamentScheduleScreen* schedule) { schedule_ = schedule; }
  // The bracket the story's tournaments show before each match (call_routine 6).
  void attachTournamentBracket(TournamentBracketScreen* bracket) {
    tournament_.attachBracket(bracket);
  }
  // What a cup match shows (StoryTournament::attachMatch).
  void attachTournamentMatch(TournamentMatchScreen* screen, const session::BattleAdapter* battle,
                             const assets::DigimonTable* species) {
    tournament_.attachMatch(screen, battle, species);
  }
  // Once per engine tick, and the confirm button for it.
  void tickTournament(double seconds, BattleScreen& battle, FieldScene& scene) {
    tournament_.tick(seconds, battle, scene);
  }
  void pressTournamentConfirm() { tournament_.pressConfirm(); }
  // A cup's intro plays: the field waits.
  [[nodiscard]] bool tournamentIntro() const { return tournament_.introPlaying(); }
  [[nodiscard]] float tournamentFade() const { return tournament_.fadeLevel(); }
  // The item trader the story's TradeShop screen opens (call_routine 2).
  void attachTrade(TradeScreen* trade) { trade_ = trade; }
  // The bird transport the story's BirdTransport screen opens (call_routine 10).
  void attachBirdTransport(features::bird_transport::BirdTransportPort* bird) { bird_ = bird; }
  // The card shop's menus the story's CardBuy and CardSell screens open (call_routine 14).
  void attachCardShop(CardShopScreen* cardShop) { cardShop_ = cardShop; }
  // The merit exchange the story's MeritShop screen opens (call_routine 1).
  void attachMeritShop(MeritShopScreen* meritShop) { meritShop_ = meritShop; }
  // The money box the story's MoneyBox screen opens and its CloseTextBox closes (call_routines 15
  // and 16).
  void attachMoneyBox(MoneyBoxScreen* moneyBox) { moneyBox_ = moneyBox; }
  // The save machine the story's SaveMenu screen opens (call_routine 48).
  void attachSaveMachine(SaveMachine* machine) { saveMachine_ = machine; }
  // The naming box the story's renaming opens (call_routine 32).
  void attachNaming(NamingBox* box, session::GameSession* session) { naming_.attach(box, session); }
  // One engine tick of the player's buttons for the story's naming box; true when it took them.
  bool pressNaming(const input::InputState& input) { return naming_.press(input); }

  // A co-op guest's battles run on the host (apps/docs/architecture/multiplayer.md, §6 decision 3):
  // with this on, a battle the story asks for is handed over (takeHandedBattle) instead of started,
  // and the story waits until finishHandedBattle gives its outcome.
  struct HandedBattle {
    // The map NPC slots the enemies are, joiners included.
    std::vector<std::int32_t> npcs;
    bool fixedFight = false;
    bool predefined = false;
  };
  void handBattlesOver(bool on) { handOver_ = on; }
  [[nodiscard]] bool handsBattlesOver() const { return handOver_; }
  // On while a partner dies: the original starts no battle while its death script holds the player.
  void holdBattles(bool on) { holdBattles_ = on; }
  // Whether a battle was refused while held since the last call.
  [[nodiscard]] bool takeHeldBattle() { return std::exchange(heldBattle_, false); }
  [[nodiscard]] std::optional<HandedBattle> takeHandedBattle() {
    return std::exchange(handed_, std::nullopt);
  }
  // Whether a handed battle waits for its outcome.
  [[nodiscard]] bool handedBattleWaits() const { return handedWaits_; }
  // The handed battle's outcome, given to the story's script on the next update.
  void finishHandedBattle(game::story::BattleOutcome outcome);
  // The handed battle runs in this game after all (the host could not run it), on the next update.
  void runHandedBattleHere();

private:
  bool takeSaveMachine(const session::StoryScreenRequest& request);
  void startBattle(session::StoryScenes& scenes, BattleScreen& battle,
                   const assets::DigimonTable* species, const FieldScene& scene,
                   const game::story::ScriptedBattle& request);

  // Whether the battle on the screen is the story's.
  bool storyBattle_ = false;
  bool handOver_ = false;
  bool holdBattles_ = false;
  bool heldBattle_ = false;
  std::optional<HandedBattle> handed_;
  bool handedWaits_ = false;
  // The story's ask of the battle handed over, kept to run it here; and whether to.
  std::optional<game::story::ScriptedBattle> handedRequest_;
  bool runHandedHere_ = false;
  std::optional<game::story::BattleOutcome> handedOutcome_;
  StoryShop shop_;
  StoryItemKeeper itemKeeper_;
  StoryGym gym_;
  StoryTournament tournament_;
  DeathScene* death_ = nullptr;
  EggBoxScreen* eggBox_ = nullptr;
  ShopHaggleScreen* shopHaggle_ = nullptr;
  DiscardScreen* discard_ = nullptr;
  JukeboxScreen* jukebox_ = nullptr;
  TournamentScheduleScreen* schedule_ = nullptr;
  TradeScreen* trade_ = nullptr;
  features::bird_transport::BirdTransportPort* bird_ = nullptr;
  CardShopScreen* cardShop_ = nullptr;
  MeritShopScreen* meritShop_ = nullptr;
  MoneyBoxScreen* moneyBox_ = nullptr;
  // Whether the story waits on a scene of the death scene.
  bool deathScene_ = false;
  CurlingScreen* curling_ = nullptr;
  // Whether the story waits on the stones game.
  bool curlingScene_ = false;
  BossArrivalScene* boss_ = nullptr;
  // Whether the story waits on the boss's arrival.
  bool bossScene_ = false;
  EndingScene* ending_ = nullptr;
  // Whether the story waits on the ending.
  bool endingScene_ = false;
  // The partner scenes that ended since the update last read them (PartnerSceneEnded).
  struct ScenesEnded {
    bool death = false;
    bool curling = false;
    bool ending = false;
  };
  ScenesEnded ended_;
  StoryNaming naming_;
  SaveMachine* saveMachine_ = nullptr;
  // Whether the story waits on the save machine.
  bool saveMachineWaits_ = false;
};

} // namespace dwe::app
