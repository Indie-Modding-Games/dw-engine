#pragma once

#include <CollectionsCupEntry.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::assets {
struct DigimonTable;
} // namespace dwe::assets

namespace dwe::session {
class GameSession;
class TournamentAdapter;
} // namespace dwe::session

namespace dwe::ui {
class Ui;
} // namespace dwe::ui

namespace dwe::app {

class CurlingCupRunner;

struct CounterCupListDesc {
  session::GameSession* session = nullptr;
  ui::Ui* ui = nullptr;
  const session::TournamentAdapter* tournament = nullptr;
  const assets::DigimonTable* species = nullptr;
};

// Whether a pack adds a cup: without one the counter is the original's.
[[nodiscard]] bool addsPackCups(const session::TournamentAdapter* tournament);

// A pack's cup the counter took: the routine that waited on the counter goes on at its end.
struct CupEntryRequest {
  std::string cup;
  bool storyWaits = false;
  // A curling cup, already queued on the rink (CurlingCupRunner): the story's tournament skips it.
  bool curling = false;
};

// The arena counter's cup list (apps/docs/modding/collections.md#entering-a-cup): the collections
// screen on its cups page, where the player may enter a pack's cup held today; a cup the partner
// may not enter leaves the receptionist's line on the screen.
class CounterCupList {
public:
  explicit CounterCupList(CounterCupListDesc desc) : desc_(desc) {}

  // Whether the counter offers the cup list.
  [[nodiscard]] bool offered() const;
  void open();
  [[nodiscard]] bool shown() const;
  // The player's pick: the refusal (its line published), or None and the screen closed.
  game::collections::CupRefusal pick(std::string_view cup);
  [[nodiscard]] bool curling(std::string_view cup) const;
  // The rink that plays curling cups: an admitted one is queued there. Without one, or without its
  // rules, the counter refuses them.
  void setCurlingCups(CurlingCupRunner* runner) { curlingCups_ = runner; }

private:
  CounterCupListDesc desc_;
  CurlingCupRunner* curlingCups_ = nullptr;
  std::int32_t notices_ = 0;
};

} // namespace dwe::app
