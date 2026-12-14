#pragma once

#include <BattleAdapter.hpp>
#include <BattleCombatant.hpp>
#include <BattleIntro.hpp>
#include <CommandShout.hpp>
#include <DamageNumbers.hpp>
#include <FighterFigure.hpp>
#include <PlayerRetreat.hpp>
#include <ScreensCommandMenu.hpp>
#include <ScreensPartnerBars.hpp>
#include <SessionMusic.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace dwe::app {

// Where an enemy's anger mark hangs on the screen, `lift` world units over its feet; the field
// scene knows (play/session/PlaySession.cpp).
using BattleEnemyAnchor =
    std::function<screens::AngerAnchor(const game::battle::Combatant&, float)>;

// What the battle shows over the fight: the numbers, the bars and the command strip.
struct BattleHudState {
  // Enemy life bars over every enemy still standing (setEnemyHpBars).
  bool enemyHpBarsAlways = false;
  // Field fights start without the opening (setQuickStart).
  bool quickStart = false;
  // The field's bag document is open over the battle.
  bool bagShown = false;
  // The numbers over the fighters (entity_text.c), and the time they have not run yet once the
  // battle is over: they go on through the victory until the last one goes.
  screens::DamageNumbers numbers;
  double numbersSeconds = 0.0;
  // Since the numbers last stepped: smooth motion draws them between their last two steps.
  double numbersShownFor = 0.0;
  // Where the fallen partner's countdown stands, taken when it shows (command_menu.c:
  // BTL_addDeathCountdown reads the partner's node once).
  std::optional<screens::WindowFraction> deathCountdownAnchor;
  // Where the finisher's charge gauge stands, taken as the aura starts (command_menu.c:
  // BTL_initializeFinisherChargeup projects the point over the partner once).
  std::optional<screens::WindowFraction> finisherGaugeCorner;
  // The player's command strip as it slides (BTL_tickCommandMenu) and the time it has not run yet
  // after the fight.
  screens::CommandMenuMotion menu;
  screens::PartnerBarsMotion bars;
  screens::CommandShout shout;
  double menuSeconds = 0.0;
};

// The opening before the fight (battle_setup.c: BTL_handleBattleIntro), the enemies it marks and
// where, and the time it has not run yet. Each battle seeds its own from their count.
struct BattleOpeningState {
  std::optional<screens::BattleIntro> intro;
  std::vector<game::battle::Combatant> enemies;
  std::vector<screens::AngerAnchor> angerAnchors;
  // The run-off marks over the NPCs on screen that are not fighting (btl.c: setFleeBubble(id, 1)).
  std::vector<screens::AngerAnchor> fleeAnchors;
  double seconds = 0.0;
  // The player running back while the banner shows (BTL_handleBattleIntro).
  std::optional<game::battle::PlayerRetreat> retreat;
  // The player running out once the partner is called back (handleFleeing), and the shade the
  // screen held as its fade to black started.
  std::optional<game::battle::PlayerFlight> escape;
  std::optional<std::int32_t> escapeShadeFrom;
};

// An NPC leaving the battle's ground, as the battle opens or after a victory: the field shows it on
// `figure`; it walks to its flee point (after a victory, once it has got up).
struct Leaver {
  std::int32_t npc = 0;
  FighterFigure figure;
  bool walking = false;
};

// The NPCs leaving after a victory (BTL_handleVictorySequence), each on its own figure, and how
// long they have walked.
struct BattleExit {
  std::vector<Leaver> leavers;
  double seconds = 0.0;
};

struct BattleLeaveState {
  // The NPCs on screen when the battle started (overworld.c:1352 keeps isOnScreen from the last
  // field tick): the battle's end takes those off the map.
  std::vector<std::int32_t> onScreenAtStart;
  // The NPCs running off during the opening, and how long they have run.
  std::vector<Leaver> fleers;
  double fleeSeconds = 0.0;
  std::optional<BattleExit> exit;
  bool enemiesLeft = false;
  // The NPCs drawn as the species a wild enemy evolved into, with the species they were: the end
  // gives them their look back.
  std::vector<std::pair<std::int32_t, std::string>> evolvedNpcs;
};

// The victory's poses and a tournament match's end.
struct BattleVictoryState {
  // A tournament match's songs (session::BattleRequest::matchMusic).
  std::optional<session::MatchMusic> matchMusic;
  // The won or lost match's song, played once the match's end is no longer held.
  std::optional<session::MusicSong> matchEndSong;
  // The time left before the victory poses' sound, once a battle is won.
  std::optional<double> victoryPoseSeconds;
  // A tournament match's end: the time left of the winner's pose and the frames after it, while
  // they run (the match has no end box).
  std::optional<double> matchEndSeconds;
  bool matchEndHeld = false;
  // The time the victory poses have played, while they do, and which of the two still plays.
  std::optional<double> posesSeconds;
  bool playerPosing = false;
  bool partnerPosing = false;
};

} // namespace dwe::app
