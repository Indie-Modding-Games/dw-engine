#pragma once

#include <BattleAdapter.hpp>
#include <ChampionShow.hpp>
#include <FieldFeature.hpp>
#include <FighterFigure.hpp>
#include <RulesetRandom.hpp>
#include <TournamentAdapter.hpp>
#include <TournamentMatchShow.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>

namespace dwe::assets {
struct DigimonTable;
}

namespace dwe::app {

class BattleScreen;
class TournamentBracketScreen;
class TournamentMatchScreen;

// What the story's tournament works with; each must outlive it.
struct TournamentPorts {
  session::TournamentAdapter* tournament = nullptr;
  session::GameSession* session = nullptr;
  TournamentBracketScreen* bracket = nullptr;
  // The match's show (game::tournament::match_show.hpp).
  TournamentMatchScreen* matchScreen = nullptr;
  const session::BattleAdapter* battleAdapter = nullptr;
  const assets::DigimonTable* species = nullptr;
};

// Where the tournament is.
struct TournamentFlow {
  // The story waits on the tournament; a match is due; a match plays.
  bool running = false;
  bool matchDue = false;
  bool matchRunning = false;
  // The board before the due match played already; the champion's climb is due.
  bool boardShown = false;
  bool championDue = false;
  // The champion's climb showed; the champion scene follows it.
  bool championNext = false;
  // The story goes on once the tournament is over (a pack's cup entered at the counter may run
  // with no script waiting).
  bool storyWaits = true;
};

// The arena the cup is fought in, and where the player and the partner stood on the map.
struct TournamentArena {
  std::optional<session::TournamentAdapter::ArenaStage> stage;
  game::field::CharacterState playerBefore;
  game::field::CharacterState partnerBefore;
};

// The fight as last seen (std_main.c: STD_DAMAGE, the fighters' places and sizes).
struct TournamentSeen {
  game::tournament::ArenaPoint partner;
  game::tournament::ArenaPoint rival;
  game::tournament::ShowBody partnerBody;
  game::tournament::ShowBody rivalBody;
  std::int32_t partnerLost = 0;
  std::int32_t rivalLost = 0;
  std::int32_t seconds = -1;
  bool partnerDown = false;
  bool rivalDown = false;
  // Where each stands, its yaw and the range of the move it performs, for the technique camera.
  std::array<game::tournament::FightFigure, 2> figures{};
};

// The match's show: the intro, the cameras, TIME UP and the letters.
struct TournamentShow {
  // The cup's own rolls for its cameras and letters (rand in the original).
  ruleset::Random random{0x3039};
  double frameSeconds = 0.0;
  bool confirm = false;
  std::optional<session::BattleRequest> request;
  std::optional<game::tournament::MatchIntro> intro;
  std::optional<game::tournament::MatchCamera> camera;
  // STD_CAMERA_STATE 10 between the matches: the arena turns behind the bracket.
  game::tournament::ArenaTurnCamera turnCamera;
  // The frame each fighter's attack was on when last seen: a lower one, or a new attack, is a move
  // that just started (STD_setupMoveExecution).
  std::array<std::optional<std::int32_t>, 2> attackFrames{};
  std::optional<game::tournament::EndCamera> endCamera;
  std::optional<game::tournament::TimeUpNotice> timeUp;
  std::optional<game::tournament::MatchLetters> letters;
  bool timeUpDone = false;
  std::optional<TournamentSeen> seen;
  std::string partnerName;
  std::string rivalName;
  std::optional<game::tournament::ShowView> view;
  std::string lettersModel;
};

// The champion scene, the partner's figure on the podium and the podium's model.
struct TournamentChampion {
  std::optional<game::tournament::ChampionShow> show;
  FighterFigure figure;
  std::string podiumModel;
};

struct TournamentParts {
  TournamentPorts ports;
  TournamentFlow flow;
  TournamentArena arena;
  TournamentShow show;
  TournamentChampion champion;
};

// The id the battle holds the rival under (StageFighters::addStageFighter), past any script id.
inline constexpr std::int32_t TournamentRivalFighter = 0x1000;
// The match's show runs at the original's 20 frames a second (STD_tickFrames).
inline constexpr double TournamentShowFrameSeconds = 1.0 / 20.0;

// Enters the arena (STD_initializeTournament) and leaves it for the map as it was.
void enterArena(TournamentParts& parts, FieldFeature& scene);
void leaveArena(TournamentParts& parts, FieldFeature& scene);
// The arena's stage with the orbit camera across these fighters (original axes).
void showArena(TournamentParts& parts, FieldFeature& scene, game::tournament::ArenaPoint partner,
               game::tournament::ArenaPoint rival);
// The arena's stage seen from this camera, with the letters' model when they show.
void showArena(TournamentParts& parts, FieldFeature& scene, const game::tournament::ShowView& view);
void showLetters(TournamentParts& parts, FieldFeature& scene,
                 const game::tournament::ShowView& view);
// STD_removeWinScene and STD_removeLoseScene: the match's show is over.
void clearShow(TournamentParts& parts, FieldFeature& scene);

// STD_runIntro before the match: the rival on its start, the intro's fighters.
bool startIntro(TournamentParts& parts, session::BattleRequest request, FieldFeature& scene);
// STD_loadChampionModels, STD_initializeChampionScene once the champion's climb is over.
bool startChampion(TournamentParts& parts);
void championFrame(TournamentParts& parts, FieldFeature& scene);

// One frame of the match's show at 20 a second.
void showFrame(TournamentParts& parts, BattleScreen& battle, FieldFeature& scene, bool confirm);

} // namespace dwe::app
