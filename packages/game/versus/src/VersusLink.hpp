#pragma once

#include <ContentPrints.hpp>
#include <PeerLink.hpp>
#include <VersusHandshake.hpp>
#include <VersusProtocol.hpp>
#include <VersusRounds.hpp>
#include <VersusSeries.hpp>

#include <array>
#include <optional>
#include <vector>

namespace dwe::game::versus {

// The versus protocol between two machines over a peer link (net::PeerLink): the guest says hello,
// the host checks the protocol, the game version and the content hash and welcomes it with the
// series, both send their lineups, whose installed species must be alike on both machines, and then
// each battle runs in lockstep (net::Lockstep, its inputs on the unreliable lane, sent again every
// InputsEvery until acknowledged) and ends with both sides telling each other its result, which
// must agree. Everything else goes on the reliable lane. A connection that fails, leaving, silence
// and any disagreement end it with a reason the screens can tell the player. It never touches a
// save.
class VersusLink : private VersusHandshake, private VersusRounds {
public:
  using VersusRounds::InputsEvery;

  // The host offers `setup`; the guest learns it from the welcome. The link must outlive this.
  // `species`: this machine's installed species, which the other side's lineup is checked against.
  static VersusLink host(net::PeerLink& link, Identity identity, SeriesSetup setup,
                         LinkTimeouts timeouts = {}, net::ContentPrints species = {});
  static VersusLink guest(net::PeerLink& link, Identity identity, LinkTimeouts timeouts = {},
                          net::ContentPrints species = {});

  // Moves the link on, reads what arrived, sends what is due and checks the timeouts.
  void poll(net::Millis now);
  using VersusRounds::failedSpecies;
  using VersusRounds::failure;
  using VersusRounds::peerLink;
  using VersusRounds::phase;

  using VersusHandshake::peer;
  using VersusHandshake::setup;
  using VersusHandshake::side;

  // This side's partners for the series (as many as its battles), in order.
  core::Result<void> sendLineup(std::vector<VersusFighter> fighters);
  [[nodiscard]] const std::optional<std::vector<VersusFighter>>& lineup(Side side) const {
    return lineups_.at(static_cast<std::size_t>(side));
  }

  // Starts the lockstep of the series' next battle; its messages from the other side wait until
  // then. Only while playing and no battle runs.
  core::Result<void> startRound();
  using VersusRounds::awaitingResult;
  using VersusRounds::finishRound;
  using VersusRounds::lockstep;
  using VersusRounds::playedTick;
  using VersusRounds::series;
  using VersusRounds::submitInput;

  // Leaves: the other side hears why, and this one fails with Left.
  void leave(LeaveReason reason = LeaveReason::Quit);

private:
  VersusLink(net::PeerLink& link, Side side, Identity identity, LinkTimeouts timeouts,
             net::ContentPrints species);
  void take(const net::Bytes& message);
  void handle(const Message& message);
  // Meets the other side; false when they disagree and the link failed.
  bool greet(const Identity& other);
  void takeLineup(const Lineup& lineup);
  void beginPlayingIfReady();

  std::array<std::optional<std::vector<VersusFighter>>, 2> lineups_;
  net::ContentPrints species_;
};

} // namespace dwe::game::versus
