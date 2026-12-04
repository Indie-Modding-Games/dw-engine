#pragma once

#include <dwe/game/coop/protocol.hpp>
#include <dwe/net/peer_link.hpp>

#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "coop/bridge/CoopBattleLink.hpp"

namespace dwe::app {

// Free roam on a guest (#450, coop-free-roam.md §13): the battles of a map the host is not on,
// shared with another guest. The map's lead runs them as the host runs its own (CoopBattles in the
// host's role) and every other guest there follows them as a guest follows the host's; their
// messages go through the host in LeadBattle envelopes. A part held while its battle runs or an
// ask waits stays until that ends, whoever leads the map by then.
class CoopLeadBattles {
public:
  enum class Part : std::uint8_t { None, Lead, Follower };
  CoopLeadBattles();
  CoopLeadBattles(const CoopLeadBattles&) = delete;
  CoopLeadBattles& operator=(const CoopLeadBattles&) = delete;
  ~CoopLeadBattles();
  // Sends a message to the host.
  using Send = std::function<core::Result<void>(const game::coop::Message&)>;

  struct Moment {
    game::coop::PlayerId self = game::coop::GuestPlayerId;
    bool roamsFree = false;
    // Empty while the map changes.
    std::string_view map;
    // The guest that leads this map, by the host's roster.
    std::optional<game::coop::PlayerId> lead;
    bool hostHere = false;
    // Another guest stands on this map.
    bool shared = false;
    // The session's guests but this one.
    std::vector<game::coop::PlayerId> guests;
    // This game fights, runs a battle for the others or waits on one: the part stays.
    bool busy = false;
    // A follower's ask waits on its lead, or it shows the lead's battle.
    bool waiting = false;
  };

  // Without word from the lead while a battle of its runs or an ask waits, the follower drops
  // that battle (CoopBattles::hostLeft): after LeadQuiet once another guest leads the map, after
  // RunnerQuiet anyway.
  static constexpr net::Millis LeadQuiet{1000};
  static constexpr net::Millis RunnerQuiet{10000};

  // Once per tick on a guest, before the battles' tick: the part this game plays now, with the
  // host's relays since the last call. An ask for a lead this game is not (any more) is refused
  // with NotHere: the asker runs it on its own.
  Part update(const Moment& moment, std::vector<game::coop::LeadBattle> received, net::Millis now,
              const Send& send);
  [[nodiscard]] Part part() const { return part_; }
  // The lead a follower follows.
  [[nodiscard]] game::coop::PlayerId runner() const { return runner_.id; }
  // The links for the battles: the lead's to each other guest, a follower's to its lead.
  [[nodiscard]] std::vector<CoopBattlePeer> peers();
  // Once: the follower lost its lead while waiting on it.
  [[nodiscard]] bool takeRunnerLost() { return std::exchange(runner_.lost, false); }
  // Once: the guests that left the session while this game led (CoopBattles::guestLeft).
  [[nodiscard]] std::vector<game::coop::PlayerId> takeGone() { return std::exchange(gone_, {}); }
  void reset();

private:
  class Link;
  Link& linkTo(game::coop::PlayerId peer);

  // The lead a follower follows, when it last heard from it, and whether it lost it.
  struct Runner {
    game::coop::PlayerId id = game::coop::GuestPlayerId;
    std::optional<net::Millis> heard;
    bool lost = false;
  };

  Part part_ = Part::None;
  Runner runner_;
  std::vector<game::coop::PlayerId> guests_;
  std::vector<game::coop::PlayerId> gone_;
  std::map<game::coop::PlayerId, std::unique_ptr<Link>> links_;
  Send send_;
};

} // namespace dwe::app
