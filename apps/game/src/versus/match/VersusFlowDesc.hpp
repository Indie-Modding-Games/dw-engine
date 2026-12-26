#pragma once

#include <BattleEvents.hpp>
#include <BattleRegistry.hpp>
#include <ContentPrints.hpp>
#include <PeerLink.hpp>
#include <ScreenSettings.hpp>
#include <SessionVersusSeries.hpp>
#include <VersusProtocol.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::app {

// A save a versus player can bring partners from: what the list shows of it and its registered
// partners.
struct VersusSave {
  // The player's name and the partner's nickname, as the save's summary has them.
  std::string player;
  std::string nickname;
  std::vector<session::RegisteredPartner> partners;
};

// What shows the series' battles besides the document: the arena with both fighters
// (versus_arena.hpp). The flow tells it each battle's start, frames and the end of the series.
class VersusBattleView {
public:
  VersusBattleView() = default;
  VersusBattleView(const VersusBattleView&) = delete;
  VersusBattleView& operator=(const VersusBattleView&) = delete;
  VersusBattleView(VersusBattleView&&) = delete;
  VersusBattleView& operator=(VersusBattleView&&) = delete;
  virtual ~VersusBattleView() = default;

  // A battle of the series starts: the view shows its fighters and readies the battle before its
  // first tick (session::VersusSeries::BattlePrep: the same on both machines).
  virtual void battleStarted(game::battle::Battle& battle) = 0;
  // A battle frame played these ticks, each with its events (none while the other machine is
  // behind, several when it catches up).
  virtual void battleFrame(const game::battle::Battle& battle,
                           std::span<const game::battle::BattleEvents> ticks) = 0;
  // The series is over, failed or left: the battle it showed goes.
  virtual void battlesOver() = 0;

  // The arena the series' battles are on (battle.yaml: versus.arenas; the same on both machines),
  // before the first battle starts.
  virtual void useArena(std::int32_t /*arena*/) {}
  // Whether the view shows something the battle waits for (the fighters' entrance and the banner
  // before the fight, its end after it): the flow holds the battle frames meanwhile, which is
  // lockstep-safe (the other machine waits for this one's inputs) and confirms nothing.
  [[nodiscard]] virtual bool presenting() const { return false; }
  // A battle frame (20 a second) while presenting(); `confirm` was pressed since the last one.
  virtual void presentFrame(bool /*confirm*/) {}
  // The score screen between battles (vs_scene.c: VS_playVersusIntroSequence) is drawn on its own:
  // the arena hides meanwhile. After the `last` battle it shows the series' winner's letters over
  // it, or the drawn series' (`winner` 0 the host, 1 the guest; none a draw).
  virtual void showScore(bool /*shown*/, bool /*last*/, std::optional<std::size_t> /*winner*/) {}
  // A sound of the menus (the system bank's: 2 a move, 3 a pick).
  virtual void menuSound(std::int32_t /*sound*/) {}
  // What the view adds to the versus document's settings.
  virtual void addSettings(screens::ScreenSettings& /*out*/) const {}
};

// What the versus flow needs from the game: the battles, who this machine is, the saves and the
// network. The callbacks let the tests run two flows over a simulated network.
struct VersusFlowDesc {
  // Must outlive the flow and have read the rules (with the ruleset's versus rules).
  const session::BattleAdapter* battles = nullptr;
  game::versus::Identity identity;
  // This machine's installed species (session::OnlineContent).
  net::ContentPrints species;
  // The saves to pick partners from, read when the player gets to pick.
  std::function<std::vector<VersusSave>()> saves;
  // A link that makes a room, for the host; one that joins the room with its code, for the guest.
  // What goes wrong on the way (no server, a wrong code, no route) is the link's failure.
  std::function<std::unique_ptr<net::PeerLink>()> host;
  std::function<std::unique_ptr<net::PeerLink>(std::string_view code)> join;
  // The seed of a new series, for the host.
  std::function<std::uint64_t()> seed;
  // Whether the series the host starts plays with the boosted techniques (the host's option).
  std::function<bool()> boostedMoves;
  // What shows the battles; none shows only the document. It must outlive the flow.
  VersusBattleView* view = nullptr;
  // Where an arena puts the host's and the guest's fighters (its start: vs_intro.c:
  // VS__placePlayer1, VS__placePlayer2); none keeps them on the rules' arena radius.
  std::function<std::optional<session::VersusPlacement>(std::int32_t arena)> placement;
};

} // namespace dwe::app
