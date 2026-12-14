#pragma once

#include <Battle.hpp>
#include <BattleAdapter.hpp>
#include <DigimonTable.hpp>
#include <FieldFeature.hpp>
#include <StoryScenes.hpp>
#include <TournamentAdapter.hpp>

#include <string_view>

#include "battle/screen/BattleScreen.hpp"
#include "tournament/medals/StoryTournamentParts.hpp"
#include "tournament_bracket_screen.hpp"
#include "tournament_match_screen.hpp"

namespace dwe::app {

// The story's tournament (call_routine 6 -> tournament.c: scriptStartTournament): it starts the
// cup on the session's tournament adapter, plays its matches one after another on the battle
// screen, gives each outcome back and, once the partner lost or won the third, tells the story,
// which reads the wins (pstat 255). The matches are fought in the arena (std_setup.c:
// STD_initializeTournament): its model and ground instead of the map, the map's characters hidden,
// and the orbit camera across the fighters (std_main.c: STD_setCameraOrbit). Before the first match
// the bracket's intro plays, before each match the board (STD_addBracket(1)) and after the final
// the champion's climb (STD_addBracket(2)); the partner is not on the field meanwhile. Each match
// opens with the intro (std_main.c: STD_runIntro: each fighter runs in under a chasing camera
// with its stats), is fought under the cup's camera (the orbit, the banner's pull-out and the
// corner view), shows TIME UP and the damage box when the time runs out
// (STD_tickBattleResultScreen) and ends with the won, lost or drawn match's letters under the
// circling camera (std_hud.c: STD_addWinScene, STD_addLoseScene; STD_startCameraIntro). After the
// champion's climb the partner stands on the podium for the champion scene
// (game::tournament::ChampionShow).
class StoryTournament {
public:
  // Both must outlive this object; without them the story's tournaments close at once.
  void attach(session::TournamentAdapter* tournament, session::GameSession* session) {
    parts_.ports.tournament = tournament;
    parts_.ports.session = session;
  }
  // The bracket's screen; without it (or without a bracket in the extraction) the matches follow
  // one another at once.
  void attachBracket(TournamentBracketScreen* bracket) { parts_.ports.bracket = bracket; }
  // What the match shows over the arena, the partner as a fighter (its stats for the intro) and
  // the species' sizes and names; without them the match starts at once.
  void attachMatch(TournamentMatchScreen* screen, const session::BattleAdapter* battle,
                   const assets::DigimonTable* species) {
    parts_.ports.matchScreen = screen;
    parts_.ports.battleAdapter = battle;
    parts_.ports.species = species;
  }
  // The confirm button was pressed (it cuts the intro short and the time-up notice).
  void pressConfirm() { parts_.show.confirm = true; }
  // Whether the intro or the champion scene plays: the field waits.
  [[nodiscard]] bool introPlaying() const {
    return parts_.show.intro.has_value() || parts_.champion.show.has_value();
  }
  // How black the champion scene's fades make the screen, from 0 to 1.
  [[nodiscard]] float fadeLevel() const {
    return parts_.champion.show ? static_cast<float>(parts_.champion.show->blackout()) : 0.0F;
  }
  // Once per engine tick: the match's show runs at the original's 20 frames a second.
  void tick(double seconds, BattleScreen& battle, FieldFeature& scene);
  // Takes the story's Tournament screen; false for any other screen.
  bool take(const session::StoryScreenRequest& request, session::StoryScenes& scenes,
            FieldFeature& scene);
  // A pack's cup entered at the counter (apps/docs/modding/collections.md#entering-a-cup), played
  // as the story's are; `storyWaits`: the counter's routine waits on it and goes on at its end.
  // False when it cannot start (logged).
  bool startAdded(std::string_view cup, bool storyWaits, session::StoryScenes& scenes,
                  FieldFeature& scene);
  // Whether a match of the tournament is on the battle screen: its outcome is the tournament's.
  [[nodiscard]] bool matchRunning() const { return parts_.flow.matchRunning; }
  // A match's outcome, once its battle screen closed.
  void matchOver(game::battle::Outcome outcome);
  // Starts the next match or ends the tournament.
  void update(session::StoryScenes& scenes, BattleScreen& battle, FieldFeature& scene);

private:
  void open(FieldFeature& scene);
  void end(session::StoryScenes& scenes, FieldFeature& scene);
  // STD_setCameraOrbit follows the fighters while a match runs; between them it stays.
  void followFight(BattleScreen& battle, FieldFeature& scene);
  // The board, the champion or the end once no match is due; false when a match is.
  bool betweenMatches(session::StoryScenes& scenes, FieldFeature& scene);
  // The next match: its intro, or the fight at once.
  void startNextMatch(session::StoryScenes& scenes, BattleScreen& battle, FieldFeature& scene);
  // STD_runMatch after the intro: the battle with both fighters where the intro left them.
  void startMatch(session::StoryScenes& scenes, BattleScreen& battle, FieldFeature& scene);

  TournamentParts parts_;
};

} // namespace dwe::app
