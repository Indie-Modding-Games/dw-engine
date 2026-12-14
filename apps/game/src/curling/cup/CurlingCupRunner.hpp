#pragma once

#include <CollectionsCurlingCup.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::session {
class CollectionRecord;
class CurlingAdapter;
class GameSession;
class StoryAdapter;
class TournamentAdapter;
} // namespace dwe::session

namespace dwe::ui {
class Ui;
} // namespace dwe::ui

namespace dwe::app {

class CurlingScreen;
class FieldFeature;

struct CurlingCupRunnerDesc {
  CurlingScreen* screen = nullptr;
  const session::CurlingAdapter* curling = nullptr;
  session::GameSession* session = nullptr;
  const session::TournamentAdapter* tournament = nullptr;
  session::StoryAdapter* story = nullptr;
  session::CollectionRecord* record = nullptr;
  ui::Ui* ui = nullptr;
};

// A curling cup a pack adds, entered at the arena counter
// (apps/docs/modding/collections.md#curling-cups): once the player walks free it takes them to the
// rink, plays the cup's matches with the stones game, shows the standings after each one on the
// curling HUD (curling_cup.* settings), marks the cup won by id and takes them back to the
// counter's map.
class CurlingCupRunner {
public:
  explicit CurlingCupRunner(CurlingCupRunnerDesc desc) : desc_(desc) {}

  // Whether curling cups can be played: the stones game's rules are there.
  [[nodiscard]] bool playable() const;
  void queue(std::string_view cup);
  [[nodiscard]] bool busy() const { return step_ != Step::Idle; }
  // Once per logic tick; `free` while the player walks free and no script runs.
  void tick(FieldFeature& scene, bool free, double seconds);

private:
  enum class Step : std::uint8_t { Idle, Queued, ToRink, Playing, Standings, Back };

  void leave(FieldFeature& scene);
  void startMatch(FieldFeature& scene);
  void matchOver(const std::array<std::int32_t, 2>& scores);
  void finish(FieldFeature& scene);
  void publish(bool standings) const;

  CurlingCupRunnerDesc desc_;
  Step step_ = Step::Idle;
  std::string cup_;
  std::string cupName_;
  std::optional<game::collections::CurlingCupRun> run_;
  std::string origin_;
  std::optional<std::int32_t> rinkStep_;
  double wait_ = 0.0;
};

} // namespace dwe::app
