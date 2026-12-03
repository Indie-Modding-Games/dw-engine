#pragma once

#include <dwe/assets/digimon_table.hpp>
#include <dwe/core/error.hpp>
#include <dwe/game/battle/battle.hpp>
#include <dwe/game/battle/player_retreat.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/screens/battle_intro.hpp>
#include <dwe/screens/battle_view.hpp>
#include <dwe/screens/command_menu.hpp>
#include <dwe/screens/command_shout.hpp>
#include <dwe/screens/damage_numbers.hpp>
#include <dwe/screens/death_countdown.hpp>
#include <dwe/screens/enemy_hp_bars.hpp>
#include <dwe/screens/finisher_gauge.hpp>
#include <dwe/screens/partner_bars.hpp>
#include <dwe/screens/stun_signs.hpp>
#include <dwe/session/battle_adapter.hpp>
#include <dwe/session/battle_effects.hpp>
#include <dwe/session/field_items_adapter.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/inventory_adapter.hpp>
#include <dwe/session/session_music.hpp>
#include <dwe/ui/ui.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "battle_effect_bodies.hpp"
#include "battle_ground.hpp"
#include "battle_scene_view.hpp"
#include "fighter_figure.hpp"

namespace dwe::app {

// The battle screen's document and the commands it sends.
inline constexpr std::string_view BattleDocument = "battle";
inline constexpr std::string_view BattleCommandName = "battle_command";
inline constexpr std::string_view BattleChargeCommand = "battle_charge";
inline constexpr std::string_view BattleCloseCommand = "battle_close";
// The end box's count: a point or a bit counted, and the bits all in (the sounds of battle_ui.c).
inline constexpr std::string_view BattleEndCountCommand = "battle_end_count";
inline constexpr std::string_view BattleEndCountedCommand = "battle_end_counted";
// The tamer's bag (battle_tick.c: tamerTickBattle opens it with its own button): open, close, and
// throw the item of a slot (the command's number) to the partner. The bag is the field's own
// (inventory.c: addInventoryUI, the partner menu's items page); its Use throws the item.
inline constexpr std::string_view BattleBagOpenCommand = "battle_bag_open";
inline constexpr std::string_view BattleBagCloseCommand = "battle_bag_close";
inline constexpr std::string_view BattleThrowCommand = "battle_throw";
// What the battle screen shows: the fight or the end box.
inline constexpr std::string_view BattlePhaseSetting = "battle.phase";
// Whether a battle runs, from its opening to the end box's close: the HUD hides what the battle's
// panels would overlap (the minimap, which the original lacks).
inline constexpr std::string_view BattleActiveSetting = "battle.active";
inline constexpr std::string_view IntroPhase = "intro";
inline constexpr std::string_view FightPhase = "fight";
// A victory's poses before the end box (battle_main.c: BTL_handleVictorySequence): no box, no
// input.
inline constexpr std::string_view VictoryPhase = "victory";
inline constexpr std::string_view EndPhase = "end";
// After the end box, while the command strip goes back up (battle_main.c:777).
inline constexpr std::string_view ClosingPhase = "closing";

class FieldScene;

struct BattleScreenDesc {
  session::GameSession* session = nullptr;
  session::BattleAdapter* battle = nullptr;
  session::InventoryAdapter* inventory = nullptr;
  // Where the beaten enemies' drops land; it may be null (then they are lost).
  session::FieldItemsAdapter* fieldItems = nullptr;
  // What the fighters walk on: the field's camera and map; it may be null (then the ruleset's arena
  // radius holds them).
  const game::battle::BattleGround* ground = nullptr;
  // Where the player and the partner strike the victory poses; it may be null (then the end box
  // opens with the poses' sound).
  FieldScene* scene = nullptr;
  // For the fighters' names; it may be null.
  const assets::DigimonTable* species = nullptr;
  // The mounted packs, for the techniques' effect scripts; without them (or without sound) the
  // techniques play no sounds.
  const assets::VirtualFileSystem* files = nullptr;
  ui::Ui* ui = nullptr;
};

// Plays a battle on the battle document: starts it through the session's battle adapter, runs it on
// the game loop's ticks, passes the player's commands to it, publishes its view, and once it ends
// gives the result to the session and shows the end box until the player closes it. The rules are
// the battle's; this only shows and forwards.
// An NPC leaving the battle's ground, as the battle opens or after a victory: the field shows it on
// `figure`; it walks to its flee point (after a victory, once it has got up).
struct Leaver {
  std::int32_t npc = 0;
  FighterFigure figure;
  bool walking = false;
};

class BattleScreen {
public:
  explicit BattleScreen(BattleScreenDesc desc) : desc_(desc) {}

  // `enemyNpcs` are the slots of the map's NPCs the enemies are, in their order: each enemy is
  // shown on its NPC (none: the enemies are not shown). A fixed fight cannot be fled
  // (FLEE_DISABLED): its enemies stay on the map after it.
  core::Result<void> start(session::BattleRequest request, std::vector<std::int32_t> enemyNpcs,
                           bool fixedFight = false);

  // The slots of the NPCs on screen that join a battle with no predefined enemies, started by
  // touching the NPC in slot `touched` (btl.c: handleBattleStart); rolls the session's random
  // numbers. The NPCs with the touched one's script id roll as any other.
  [[nodiscard]] std::vector<std::int32_t> joiningNpcs(std::int32_t touched, bool fixedFight);

  // Whether the battle, its end box, the beaten enemies' exit or the command strip going back up
  // is on screen: the field and the game clock wait meanwhile.
  [[nodiscard]] bool active() const {
    return battle_.has_value() || ending_ || exit_.has_value() || closing_;
  }
  // Enemy life bars (an engine improvement, play_session.hpp: EnemyHpBarsSetting): a bar over every
  // enemy still standing for the whole fight, cups too. Off, the original's: a wild enemy's bar a
  // while after it is hit (Battle::hpBarShown) and none in a cup.
  void setEnemyHpBars(bool always);
  // Quick battle start (an engine improvement, play_session.hpp: QuickBattleStartSetting): a field
  // fight starts on its first frame, without the original's opening (the anger marks, the banner
  // and the player running back); a cup's match keeps its own.
  void setQuickStart(bool quick) { quickStart_ = quick; }
  // Whether a fight runs (from its start to its end box), the time a quick battle plays at x2.
  [[nodiscard]] bool fighting() const { return battle_.has_value(); }
  // Whether the player has to react in time: the finisher's charge (command_menu.c:
  // BTL_tickFinisherChargeup), the fallen partner's countdown (BTL_tickDeathCountdown), the bag
  // open over the fight or an item in the hand or on its way. A quick battle waits at the
  // original's speed meanwhile (battle_speed.hpp).
  [[nodiscard]] bool reacting() const;
  // Other players watch or fight it: no quick battle speed-up.
  void setCoopShared(bool shared) { coopShared_ = shared; }
  // Another player's game runs the map's NPCs (free roam, a map the host is not on, led by
  // another guest): a battle here takes off its enemies only, the others stay theirs.
  void setNpcsMirrored(bool mirrored) { npcsMirrored_ = mirrored; }
  // The outcome of the last battle, once, after its end box is closed: what a story battle reads.
  [[nodiscard]] std::optional<game::battle::Outcome> takeOutcome();
  // The battle_win debug command: the enemies fall at once; false when no fight is running.
  bool defeatEnemies();
  // The battle_lose debug command: the partner falls at once; false when no fight is running.
  bool defeatPartner();
  bool defeatAlly(game::coop::PlayerId owner);
  // The battle_time_up debug command: a cup match's clock runs out, `side` ("win", "lose" or ""
  // for a draw) having dealt more damage; false when no fight is running.
  bool runOutClock(std::string_view side);
  // The battle on screen until its end box closes, for a bug report and --trace; nothing otherwise.
  [[nodiscard]] const game::battle::Battle* battle() const { return battle_ ? &*battle_ : nullptr; }
  // The slots of the map NPCs the enemies are, in the battle's order.
  [[nodiscard]] std::span<const std::int32_t> enemyNpcs() const { return enemyNpcs_; }
  // The opening's banner is on screen (a cup's camera pulls out meanwhile: std_main.c:
  // STD_combatSetup).
  [[nodiscard]] bool introShowing() const { return intro_.has_value(); }
  // A cup match's end waits while the cup shows what follows the time running out (std_main.c:
  // STD_tickBattleResultScreen runs before STD_deinitializeCombat).
  void holdMatchEnd(bool hold) { matchEndHeld_ = hold; }
  // A cup match is over and its end (the winner's pose) plays.
  [[nodiscard]] bool matchEnding() const { return matchEndSeconds_.has_value(); }

  // One logic tick of the battle and the view of it. The battle runs once its opening is over.
  void tick(double seconds);

  // Where an enemy's anger mark hangs on the screen, `lift` world units over its feet; the field
  // scene knows (play_session.cpp).
  using EnemyAnchor = std::function<screens::AngerAnchor(const game::battle::Combatant&, float)>;
  // Once a drawn frame: places the anger marks of the opening over the enemies, while they show,
  // and hands the opening's frame to its document.
  void showIntro(const EnemyAnchor& anchor);

  // Takes the battle document's commands; false for any other command. In a visitor's battle this
  // player only helps: the strip's commands and the finisher's button do nothing.
  bool handle(const ui::UiCommand& command);

  // Co-op battles (battle_screen_coop.cpp; apps/docs/architecture/multiplayer.md, §6 decision 3).
  // The running battle's partner is a visitor's (a co-op guest's, session::BattleRequest::visitor):
  // that player commands it from its own game, and this one watches and helps.
  [[nodiscard]] bool visiting() const { return visiting_; }
  // Co-op: the other players' partners that join the next field battle beside the fighting one
  // (apps/docs/architecture/coop-combat.md §4): a guest's (its visitor) or this game's own (no
  // visitor, in a guest's battle). CoopBattles keeps it current; none in the original's battles,
  // the cups' and versus matches, nor a battle without the tamer.
  struct CoopAlly {
    game::coop::PlayerId owner = game::coop::HostPlayerId;
    std::optional<session::VisitingPartner> visitor;
  };
  void setCoopAllies(std::vector<CoopAlly> allies) { coopAllies_ = std::move(allies); }
  // Co-op: the player whose partner fights the next visitor's battle (PlaySession::
  // startVisitorBattle), and how the next field battle with partners of other players scales its
  // enemies (apps/docs/architecture/coop-difficulty.md; CoopBattles keeps it current: the host's
  // coop_difficulty and the players on the map who help without a partner in it).
  void setVisitorOwner(game::coop::PlayerId owner) { visitorOwner_ = owner; }
  void setCoopScaling(game::battle::CoopScaling scaling) { coopScaling_ = scaling; }
  // The partner player `owner` commands in the running battle, if any.
  [[nodiscard]] std::optional<game::battle::FighterId> fighterOf(game::coop::PlayerId owner) const;
  // The allies' results once the battle finished (for the guests' games), once.
  [[nodiscard]] std::vector<game::battle::AllyResult> takeAllyResults() {
    return std::exchange(allyResults_, {});
  }
  // A player who left the battle (its link went, or it changed maps): withdrawCoopAlly.
  void withdrawAlly(game::coop::PlayerId owner);
  [[nodiscard]] std::vector<game::coop::BattleThrow> coopThrows() const;
  // What the screen shows, for the other player's screen: the opening, the fight, the victory's
  // poses, the end box, or what follows it.
  [[nodiscard]] game::coop::BattlePhase coopPhase() const;
  // A command of another player for its own partner (the visitor's or its ally), as its strip
  // would give it; false when the battle does not take it now.
  bool commandFromPlayer(game::coop::PlayerId owner, game::battle::Command command);
  // The same in a Folder battle: an order (protocol's battleOrderValue) or a stance.
  bool orderFromPlayer(game::coop::PlayerId owner, std::int32_t order);
  bool stanceFromPlayer(game::coop::PlayerId owner, game::battle::Stance stance);
  // Another player's press of the finisher's charge buttons: its own partner's finisher takes it
  // whole, another's as a cheer.
  void cheer(game::coop::PlayerId from);
  // An item from another player's own bag thrown at `target` when that is a partner still in the
  // battle, else at its own partner (the fighting one when it has none in the battle): this game's
  // bag lends it one and throws it, so its own count does not change. False when it is not thrown.
  bool throwLentItem(game::coop::PlayerId from, std::string_view itemId,
                     std::optional<game::battle::FighterId> target = std::nullopt);
  // The other player closes the end box.
  void closeEnd() { close(); }
  // A visitor's battle's result once it finished (for the visitor's own game), once.
  [[nodiscard]] std::optional<game::battle::BattleResult> takeVisitorResult() {
    return std::exchange(visitorResult_, std::nullopt);
  }
  // The NPC slots the battle took off the map (they stay off until the map loads again), since
  // the last call.
  [[nodiscard]] std::vector<std::int32_t> takeLeftMap() { return std::exchange(leftMap_, {}); }
  // How the last battle ended, once, for the other player's screen (the story takes takeOutcome).
  // A friendly duel (battle_screen_duel.cpp; session::BattleRequest::duel): the rival's player,
  // while one runs; its result once, after it ended (no end box, nothing applied to the session).
  [[nodiscard]] std::optional<game::coop::PlayerId> duelRival() const { return duelRival_; }
  [[nodiscard]] std::optional<game::battle::BattleResult> takeDuelResult() {
    return std::exchange(duelResult_, std::nullopt);
  }
  // Player `owner` gives its duel up (it left the session or the map): the other side wins.
  bool concedeDuel(game::coop::PlayerId owner);
  [[nodiscard]] std::optional<game::battle::Outcome> takeCoopOutcome() {
    return std::exchange(coopOutcome_, std::nullopt);
  }
  [[nodiscard]] const std::optional<game::battle::Outcome>& coopOutcome() const {
    return coopOutcome_;
  }
  // Whether the running battle is a fixed fight (story trigger 1: no Run).
  [[nodiscard]] bool fixedFight() const { return fixedFight_; }
  // The original's square button (battle_tick.c: handleCommands): calls the finisher once its
  // gauge is full, whatever command the strip has.
  void pressFinisher();

private:
  // battle_screen_coop.cpp: the co-op allies a field battle starts with (setCoopAllies), where the
  // field has them and their players.
  void addCoopAllies(session::BattleRequest& request) const;
  [[nodiscard]] std::optional<std::int32_t> npcOfFighter(game::battle::FighterId id) const;
  // The partner a thrower's item lands on: its own while it is in the battle, else the fighting
  // one.
  [[nodiscard]] game::battle::FighterId throwTargetOf(game::battle::FighterId thrower) const;
  // A co-op player's picked target when it is a partner still in the battle; none otherwise.
  [[nodiscard]] std::optional<game::battle::FighterId>
  coopTargetOf(std::optional<game::battle::FighterId> target) const;
  [[nodiscard]] screens::NameKeys names() const;
  void publish() const;
  void tickIntro(double seconds);
  // Quick battle start: what the opening leaves behind, at once.
  void skipIntro();
  // battle_screen_retreat.cpp: the player's run back during the banner.
  void startRetreat();
  void stepRetreat();
  void endRetreat();
  void placePlayer(game::battle::Point at, game::battle::Facing facing) const;
  void standPlayer() const;
  // battle_screen_retreat.cpp: the player's run out when the partner is called back, and the fade
  // to black over it.
  void stepEscape();
  void startEscape();
  void fadeEscape();
  void endEscape();
  void facePlayerToPartner(game::battle::Point partner) const;
  void tickVictory(double seconds);
  void tickMatchEnd(double seconds);
  void startPoses();
  void tickPoses(double seconds);
  void releasePoses();
  void openEndBox() const;
  void playSound(std::int64_t sound) const;
  void publishIntro() const;
  void tickBattle(double seconds);
  // A Folder stance chosen on the strip, which the opening takes.
  [[nodiscard]] bool openingStance(const ui::UiCommand& command) const;
  void takeFigures();
  void showEffects() const;
  void showStatusVisuals() const;
  void stepFieldEffects(const game::battle::BattleEvents& frame) const;
  // The numbers the frame's hits, blocks and poison pop out of the fighters, and one frame of them.
  void stepNumbers(const game::battle::BattleEvents& frame);
  void tickNumbers(double seconds);
  void publishNumbers() const;
  void publishNumbersBetween() const;
  // The enemies' HP bars beside them (battle_main.c: BTL_renderEnemyHPBars); none without a battle.
  void publishHpBars();
  void showFighters(double seconds);
  void standPartner(std::uint32_t clip, std::string_view origin);
  void openBag();
  // Keeps the bag's document and the battle's bag together: the bag closes when its document goes,
  // and the document goes when the battle closed the bag or ended.
  void syncBag();
  void throwItem(double slot);
  // battle_screen_throw.cpp: the player's throw and the item on its way to the partner (main.c:
  // startThrowingItem, tickThrownItem, renderThrownItem), a battle frame at a time. In co-op
  // `hand` is another player whose body throws it on this game (none: this game's own player).
  void startThrow(assets::ItemHandle item,
                  game::battle::FighterId thrower = game::battle::PartnerId,
                  std::optional<game::coop::PlayerId> hand = std::nullopt);
  void stepThrow();
  void holdThrown();
  void showThrown() const;
  void endThrow();
  void finish();
  void close();
  // battle_screen_exit.cpp: an NPC off the map until it loads again (takeLeftMap).
  bool takeOff(std::int32_t npc);
  // battle_screen_exit.cpp: what the battle leaves on the map.
  [[nodiscard]] bool offScreen(std::int32_t npc, float x, float z) const;
  [[nodiscard]] std::vector<std::int32_t> npcsOnScreen() const;
  // The fighting partner on the field's ground, in world axes.
  [[nodiscard]] glm::vec3 partnerWorld() const;
  // The NPCs not fighting that run off as the battle opens (battle_setup.c: BTL_handleBattleIntro).
  void startFlight();
  // Where the run-off marks hang, `lift` over each runner's species height, as the anger marks.
  [[nodiscard]] std::vector<screens::AngerAnchor> runOffAnchors(float lift) const;
  [[nodiscard]] screens::AngerAnchor keptOnScreen(screens::AngerAnchor anchor) const;
  [[nodiscard]] bool stepFlight(double seconds);
  void endFlight();
  void startExit();
  [[nodiscard]] float walkSpeed(std::int32_t npc) const;
  void startWalk(Leaver& leaver) const;
  void tickExit(double seconds);
  void endExit();
  // command_menu.c: the command strip's motion, a frame at the battle's rate outside the fight and
  // the opening, and its slide back up once the battle is over.
  void stepMenu(bool fighting);
  // The strip's and the partner's bars' settings, under the strip's revision.
  void publishMenu() const;
  // command_shout.c: the player's shout with a command the partner takes, and its frames.
  void shout(game::battle::Command command);
  void stepShout();
  void publishShout() const;
  void tickMenu(double seconds);
  void closeMenu();
  void finishDuel(const game::battle::BattleResult& result);
  [[nodiscard]] session::BattleMusicFacts musicFactsOf(const session::BattleRequest& request) const;

  BattleScreenDesc desc_;
  std::optional<game::battle::Battle> battle_;
  // data/battle's flattened_shots: each original type's shot sprite column, read on the first
  // battle; empty when the packs have none (an extraction made before dwx read it).
  std::optional<ShotColumns> shotColumns_;
  // What the effects read of the fighters; it outlives effects_.
  std::optional<BattleEffectBodies> bodies_;
  std::optional<FighterGround> ground_;
  std::optional<session::BattleEffects> effects_;
  // The effects' frames so far, for the scene to tell a new frame from the same one shown again
  // (FieldScene::setEffects).
  std::uint64_t effectFrames_ = 0;
  // When the techniques' effects reach their targets (game::battle::ScriptedFlights), from the
  // effect scripts and the bodies.
  std::optional<game::battle::ScriptedFlights> flights_;
  bool ending_ = false;
  // A visitor's battle (visiting()), its result for the visitor's game, and the NPCs it took off.
  bool visiting_ = false;
  std::optional<game::battle::BattleResult> visitorResult_;
  std::vector<std::int32_t> leftMap_;
  std::optional<game::battle::Outcome> coopOutcome_;
  // setCoopAllies; the partner this game's player commands (the partner, or in a visitor's battle
  // its own ally, or none); the allies' results.
  std::vector<CoopAlly> coopAllies_;
  game::coop::PlayerId visitorOwner_ = game::coop::GuestPlayerId;
  game::battle::CoopScaling coopScaling_;
  std::optional<game::battle::FighterId> localFighter_;
  std::optional<game::coop::PlayerId> duelRival_;
  std::optional<game::battle::BattleResult> duelResult_;
  std::vector<game::battle::AllyResult> allyResults_;
  // The field's bag document is open over the battle.
  // Enemy life bars over every enemy still standing (setEnemyHpBars).
  bool enemyHpBarsAlways_ = false;
  // Field fights start without the opening (setQuickStart).
  bool quickStart_ = false;
  bool bagShown_ = false;
  // The numbers over the fighters (entity_text.c), and the time they have not run yet once the
  // battle is over: they go on through the victory until the last one goes.
  screens::DamageNumbers numbers_;
  double numbersSeconds_ = 0.0;
  // Since the numbers last stepped: smooth motion draws them between their last two steps.
  double numbersShownFor_ = 0.0;
  // The opening before the fight (battle_setup.c: BTL_handleBattleIntro), the enemies it marks and
  // where, and the time it has not run yet. Each battle seeds its own from their count.
  std::optional<screens::BattleIntro> intro_;
  std::vector<game::battle::Combatant> introEnemies_;
  std::vector<screens::AngerAnchor> angerAnchors_;
  // The run-off marks over the NPCs on screen that are not fighting (btl.c: setFleeBubble(id, 1)).
  std::vector<screens::AngerAnchor> fleeAnchors_;
  double introSeconds_ = 0.0;
  // The player running back while the banner shows (BTL_handleBattleIntro).
  std::optional<game::battle::PlayerRetreat> retreat_;
  // The player running out once the partner is called back (handleFleeing), and the shade the
  // screen held as its fade to black started.
  std::optional<game::battle::PlayerFlight> escape_;
  std::optional<std::int32_t> escapeShadeFrom_;
  // Where the partner stood as the fight's last frame began: the player looks there
  // (tamerTickBattle runs before BTL_battleMain moves the fighters).
  std::optional<game::battle::Point> partnerBeforeFrame_;
  std::uint32_t battlesStarted_ = 0;
  std::optional<game::battle::Outcome> outcome_;
  // Whether the battle on the end box was won: the field's music comes back when it closes.
  bool won_ = false;
  // A tournament match's songs (session::BattleRequest::matchMusic).
  std::optional<session::MatchMusic> matchMusic_;
  // The won or lost match's song, played once the match's end is no longer held.
  std::optional<session::MusicSong> matchEndSong_;
  // The time left before the victory poses' sound, once a battle is won.
  std::optional<double> victoryPoseSeconds_;
  // A tournament match's end: the time left of the winner's pose and the frames after it, while
  // they run (the match has no end box).
  std::optional<double> matchEndSeconds_;
  bool matchEndHeld_ = false;
  // The time the victory poses have played, while they do, and which of the two still plays.
  std::optional<double> posesSeconds_;
  bool playerPosing_ = false;
  // The item the player threw, while it is in the hand or on its way, and whether the throw's clip
  // still plays.
  struct ThrownSprite {
    std::int32_t icon = 0;
    std::uint8_t palette = 0;
    std::optional<game::battle::ItemFlight> flight;
    // Whose player threw it (co-op: this player's own ally).
    game::battle::FighterId thrower = game::battle::PartnerId;
    // Co-op: the other player whose hand holds it (none: this game's own player's).
    std::optional<game::coop::PlayerId> hand;
    std::uint16_t serial = 0;
    std::string item;
    std::optional<game::battle::FighterId> target;
  };
  std::optional<ThrownSprite> thrown_;
  std::uint16_t throwSerial_ = 0;
  struct LandedThrow {
    game::coop::BattleThrow thrown;
    std::int32_t framesLeft = 0;
  };
  std::vector<LandedThrow> landedThrows_;
  bool playerThrowing_ = false;
  // Co-op: the other players whose throw's clip still plays.
  std::vector<game::coop::PlayerId> coopThrowing_;
  bool partnerPosing_ = false;
  // The battle's map and the items its beaten enemies left: they land on the ground when the end
  // box closes (battle_ui.c: handleBattleEndBox calls spawnDroppedItems last).
  std::string map_;
  std::vector<game::battle::Drop> drops_;
  // The fighters as the field shows them, the partner first, from the battle's state while it runs
  // and as it left them until the end box closes; the NPC each enemy is.
  std::vector<FighterFigure> figures_;
  std::vector<std::int32_t> enemyNpcs_;
  // Who each fighter after the partner is drawn on: the enemies' NPCs, then the co-op allies'
  // slots (FieldScene::allyFighterSlot). The beaten enemies' figures are let go as they get up.
  std::vector<std::int32_t> fighterNpcs_;
  bool coopShared_ = false;
  bool npcsMirrored_ = false;
  bool enemiesLeft_ = false;
  // Where the fallen partner's countdown stands, taken when it shows (command_menu.c:
  // BTL_addDeathCountdown reads the partner's node once).
  std::optional<screens::WindowFraction> deathCountdownAnchor_;
  // Where the finisher's charge gauge stands, taken as the aura starts (command_menu.c:
  // BTL_initializeFinisherChargeup projects the point over the partner once).
  std::optional<screens::WindowFraction> finisherGaugeCorner_;
  std::uint32_t partnerStance_ = 0;
  // FLEE_DISABLED, and the NPCs on screen when the battle started (overworld.c:1352 keeps
  // isOnScreen from the last field tick): the battle's end takes those off the map.
  bool fixedFight_ = false;
  std::vector<std::int32_t> onScreenAtStart_;
  // The NPCs running off during the opening, and how long they have run.
  std::vector<Leaver> fleers_;
  double fleeSeconds_ = 0.0;
  // The NPCs leaving after a victory (BTL_handleVictorySequence), each on its own figure, and how
  // long they have walked.
  struct Exit {
    std::vector<Leaver> leavers;
    double seconds = 0.0;
  };
  std::optional<Exit> exit_;
  // The player's command strip as it slides (BTL_tickCommandMenu), the time it has not run yet
  // after the fight, and whether it is going back up before the battle ends.
  screens::CommandMenuMotion menu_;
  screens::PartnerBarsMotion bars_;
  screens::CommandShout shout_;
  double menuSeconds_ = 0.0;
  bool closing_ = false;
};

} // namespace dwe::app
