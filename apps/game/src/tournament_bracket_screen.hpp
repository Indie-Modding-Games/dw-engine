#pragma once

#include <BracketAnimation.hpp>
#include <DigimonTable.hpp>
#include <GameSession.hpp>
#include <ScreenSettings.hpp>
#include <TournamentAdapter.hpp>
#include <Ui.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::app {

inline constexpr std::string_view TournamentBracketDocument = "tournament_bracket";

struct TournamentBracketScreenDesc {
  // They must outlive the screen; without a bracket in the tournament adapter the cups are fought
  // without the board.
  session::TournamentAdapter* tournament = nullptr;
  session::GameSession* session = nullptr;
  const assets::DigimonTable* species = nullptr;
  ui::Ui* ui = nullptr;
};

// The cup's bracket on the tournament_bracket document (std_setup.c: STD_tournamentMain;
// std_main.c: STD_addBracketIntro, STD_addBracket, STD_removeBracket): the grade's card over the
// board as the cup opens, then before each of the partner's matches the board plays the other
// matches and the partner's comes up, and after the final the champion climbs to the top. The
// pictures are the player's extraction; the animation is game::tournament::BracketAnimation at the
// original's 20 frames a second. The field and the game time wait while it plays.
class TournamentBracketScreen {
public:
  explicit TournamentBracketScreen(TournamentBracketScreenDesc desc) : desc_(desc) {}

  // The cup started: the intro plays. False (logged) when there is no bracket to show.
  bool open();
  // STD_addBracket(1) before a match, STD_addBracket(2) after the final.
  void show(game::tournament::BracketShow show);
  // The partner's match is over (STD_MATCH_RESULT).
  void matchOver(bool won);
  // The tournament is over: the board goes and the map's music comes back.
  void close();
  [[nodiscard]] bool opened() const { return animation_.has_value(); }
  // The intro, a board or the champion's fade plays: the tournament waits.
  [[nodiscard]] bool playing() const { return phase_ != Phase::Hidden; }
  // Once per engine tick.
  void tick(double seconds);

private:
  enum class Phase : std::uint8_t { Hidden, Intro, Board, Tail };
  // The cup as it opened: the intro's card image, the grade and the entrants' species.
  struct BracketCup {
    std::string card;
    std::string grade;
    std::array<std::int32_t, game::tournament::Entrants> species{};
  };
  // What the board is up to: a match of the round, or the champion's climb.
  struct BracketShowing {
    game::tournament::BracketShow show = game::tournament::BracketShow::Match;
    std::size_t round = 0;
  };

  void frame();
  void hide();
  [[nodiscard]] screens::ScreenSettings settings() const;

  TournamentBracketScreenDesc desc_;
  std::optional<game::tournament::BracketAnimation> animation_;
  std::optional<game::tournament::BracketRules> rules_;
  Phase phase_ = Phase::Hidden;
  BracketShowing showing_;
  BracketCup cup_;
  double seconds_ = 0.0;
  std::int32_t tailFrames_ = 0;
  bool musicPlayed_ = false;
};

} // namespace dwe::app
