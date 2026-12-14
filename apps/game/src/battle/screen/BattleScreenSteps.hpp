#pragma once

#include <Battle.hpp>
#include <BattleAdapter.hpp>
#include <BattleView.hpp>
#include <CoopProtocol.hpp>
#include <CoreError.hpp>
#include <SessionMusic.hpp>
#include <Ui.hpp>

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "battle/screen/BattleScreen.hpp"

// The battle screen's steps: free functions over its state, one part of the screen per file. Only
// the battle screen's own files include this.
namespace dwe::app::battle_steps {

// The original's battle runs at 20 frames a second.
inline constexpr double IntroFrameSeconds = 1.0 / 20.0;

[[nodiscard]] bool active(const BattleScreenState& s);

// BattleStart.cpp.
[[nodiscard]] core::Result<void> start(BattleScreenState& s, session::BattleRequest request,
                                       std::vector<std::int32_t> enemyNpcs, bool fixedFight);
[[nodiscard]] session::BattleMusicFacts musicFactsOf(const BattleScreenState& s,
                                                     const session::BattleRequest& request);

// BattleFightTick.cpp.
void tick(BattleScreenState& s, double seconds);
// The fighting partner on the field's ground, in world axes.
[[nodiscard]] glm::vec3 partnerWorld(const BattleScreenState& s);
// A Folder stance chosen on the strip, which the opening takes.
[[nodiscard]] bool openingStance(const BattleScreenState& s, game::battle::Command chosen);
void tickBattle(BattleScreenState& s, double seconds);
void showEffects(const BattleScreenState& s);
void showStatusVisuals(const BattleScreenState& s);
void stepFieldEffects(const BattleScreenState& s, const game::battle::BattleEvents& frame);
void stepWildEvolution(BattleScreenState& s, const game::battle::BattleEvents& frame);
[[nodiscard]] bool reacting(const BattleScreenState& s);
void takeFigures(BattleScreenState& s);
void showFighters(BattleScreenState& s, double seconds);
void standPartner(BattleScreenState& s, std::uint32_t clip, std::string_view origin);
void playSound(const BattleScreenState& s, std::int64_t sound);

// BattleNumbers.cpp.
// The numbers the frame's hits, blocks and poison pop out of the fighters, and one frame of them.
void stepNumbers(BattleScreenState& s, const game::battle::BattleEvents& frame);
void tickNumbers(BattleScreenState& s, double seconds);
void publishNumbers(const BattleScreenState& s);
void publishNumbersBetween(const BattleScreenState& s);
void setEnemyHpBars(BattleScreenState& s, bool always);
// The enemies' HP bars beside them (battle_main.c: BTL_renderEnemyHPBars); none without a battle.
void publishHpBars(BattleScreenState& s);

// BattleVictory.cpp.
void tickVictory(BattleScreenState& s, double seconds);
void tickMatchEnd(BattleScreenState& s, double seconds);
void startPoses(BattleScreenState& s);
void tickPoses(BattleScreenState& s, double seconds);
void releasePoses(BattleScreenState& s);
void openEndBox(const BattleScreenState& s);
void finish(BattleScreenState& s);
bool defeatEnemies(BattleScreenState& s);
bool runOutClock(BattleScreenState& s, std::string_view side);
bool defeatPartner(BattleScreenState& s);
bool defeatAlly(BattleScreenState& s, game::coop::PlayerId owner);
// Publishes BattleEnded once the screen gave the field back after a battle with an outcome.
void publishEnd(BattleScreenState& s);
void close(BattleScreenState& s);

// BattleOpening.cpp.
void tickIntro(BattleScreenState& s, double seconds);
// Quick battle start: what the opening leaves behind, at once.
void skipIntro(BattleScreenState& s);
[[nodiscard]] screens::AngerAnchor keptOnScreen(const BattleScreenState& s,
                                                screens::AngerAnchor anchor);
void showIntro(BattleScreenState& s, const BattleEnemyAnchor& anchor);
void publishIntro(const BattleScreenState& s);

// BattleCommands.cpp.
// The battle document's orders (BattleOrders); the opening holds the ones that start something.
[[nodiscard]] bool heldByIntro(const BattleScreenState& s);
void order(BattleScreenState& s, const ui::UiValue& value);
void charge(BattleScreenState& s);
void closeBag(BattleScreenState& s);
void useBag(BattleScreenState& s, const ui::UiValue& slot);
void endCount(const BattleScreenState& s);
void endCounted(const BattleScreenState& s);
void pressFinisher(BattleScreenState& s);
[[nodiscard]] screens::NameKeys names(const BattleScreenState& s);
void publish(const BattleScreenState& s);
void openBag(BattleScreenState& s);
// Keeps the bag's document and the battle's bag together: the bag closes when its document goes,
// and the document goes when the battle closed the bag or ended.
void syncBag(BattleScreenState& s);
void throwItem(BattleScreenState& s, double slot);
// command_menu.c: the command strip's motion, a frame at the battle's rate outside the fight and
// the opening, and its slide back up once the battle is over.
void stepMenu(BattleScreenState& s, bool fighting);
// The strip's and the partner's bars' settings, under the strip's revision.
void publishMenu(const BattleScreenState& s);
void tickMenu(BattleScreenState& s, double seconds);
void closeMenu(BattleScreenState& s);
// command_shout.c: the player's shout with a command the partner takes, and its frames.
void shout(BattleScreenState& s, game::battle::Command command);
void stepShout(BattleScreenState& s);
void publishShout(const BattleScreenState& s);

// BattleScreenCoop.cpp.
[[nodiscard]] game::coop::BattlePhase coopPhase(const BattleScreenState& s);
// The co-op allies a field battle starts with (setCoopAllies), where the
// field has them and their players.
void addCoopAllies(const BattleScreenState& s, session::BattleRequest& request);
[[nodiscard]] std::optional<game::battle::FighterId> fighterOf(const BattleScreenState& s,
                                                               game::coop::PlayerId owner);
void withdrawAlly(BattleScreenState& s, game::coop::PlayerId owner);
[[nodiscard]] std::optional<std::int32_t> npcOfFighter(const BattleScreenState& s,
                                                       game::battle::FighterId id);
// The partner a thrower's item lands on: its own while it is in the battle, else the fighting
// one.
[[nodiscard]] game::battle::FighterId throwTargetOf(const BattleScreenState& s,
                                                    game::battle::FighterId thrower);
// A co-op player's picked target when it is a partner still in the battle; none otherwise.
[[nodiscard]] std::optional<game::battle::FighterId>
coopTargetOf(const BattleScreenState& s, std::optional<game::battle::FighterId> target);
bool commandFromPlayer(BattleScreenState& s, game::coop::PlayerId owner,
                       game::battle::Command command);
bool orderFromPlayer(BattleScreenState& s, game::coop::PlayerId owner, std::int32_t order);
bool stanceFromPlayer(BattleScreenState& s, game::coop::PlayerId owner,
                      game::battle::Stance stance);
void cheer(BattleScreenState& s, game::coop::PlayerId from);
bool throwLentItem(BattleScreenState& s, game::coop::PlayerId from, std::string_view itemId,
                   std::optional<game::battle::FighterId> target = std::nullopt);

// BattleScreenDuel.cpp.
void finishDuel(BattleScreenState& s, const game::battle::BattleResult& result);
bool concedeDuel(BattleScreenState& s, game::coop::PlayerId owner);

// BattleScreenExit.cpp.
// What the battle leaves on the map.
[[nodiscard]] bool offScreen(const BattleScreenState& s, std::int32_t npc, float x, float z);
[[nodiscard]] std::vector<std::int32_t> npcsOnScreen(const BattleScreenState& s);
[[nodiscard]] std::vector<std::int32_t> joiningNpcs(BattleScreenState& s, std::int32_t touched,
                                                    bool fixedFight);
[[nodiscard]] float walkSpeed(const BattleScreenState& s, std::int32_t npc);
void startWalk(const BattleScreenState& s, Leaver& leaver);
void startExit(BattleScreenState& s);
// The NPCs not fighting that run off as the battle opens (battle_setup.c: BTL_handleBattleIntro).
void startFlight(BattleScreenState& s);
// Where the run-off marks hang, `lift` over each runner's species height, as the anger marks.
[[nodiscard]] std::vector<screens::AngerAnchor> runOffAnchors(const BattleScreenState& s,
                                                              float lift);
[[nodiscard]] bool stepFlight(BattleScreenState& s, double seconds);
void endFlight(BattleScreenState& s);
void tickExit(BattleScreenState& s, double seconds);
void endExit(BattleScreenState& s);
// An NPC off the map until it loads again (takeLeftMap).
bool takeOff(BattleScreenState& s, std::int32_t npc);

// BattleScreenRetreat.cpp.
// The player's run back during the banner.
void startRetreat(BattleScreenState& s);
void stepRetreat(BattleScreenState& s);
void endRetreat(BattleScreenState& s);
void standPlayer(const BattleScreenState& s);
void placePlayer(const BattleScreenState& s, game::battle::Point at, game::battle::Facing facing);
// The player's run out when the partner is called back, and the fade
// to black over it.
void stepEscape(BattleScreenState& s);
void startEscape(BattleScreenState& s);
void fadeEscape(BattleScreenState& s);
void endEscape(BattleScreenState& s);
void facePlayerToPartner(const BattleScreenState& s, game::battle::Point partner);

// BattleScreenThrow.cpp.
// The player's throw and the item on its way to the partner (main.c:
// startThrowingItem, tickThrownItem, renderThrownItem), a battle frame at a time. In co-op
// `hand` is another player whose body throws it on this game (none: this game's own player).
void startThrow(BattleScreenState& s, assets::ItemHandle item,
                game::battle::FighterId thrower = game::battle::PartnerId,
                std::optional<game::coop::PlayerId> hand = std::nullopt);
void stepThrow(BattleScreenState& s);
void holdThrown(const BattleScreenState& s, BattleThrownSprite& thrown);
void showThrown(const BattleScreenState& s);
[[nodiscard]] std::vector<game::coop::BattleThrow> coopThrows(const BattleScreenState& s);
void endThrow(BattleScreenState& s);

} // namespace dwe::app::battle_steps
