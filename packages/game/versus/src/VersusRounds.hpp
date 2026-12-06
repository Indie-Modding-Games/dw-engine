#pragma once

#include <VersusLockstep.hpp>
#include <VersusSeries.hpp>

#include <optional>

namespace dwe::game::versus {

// The battles of the series one by one: each ends with both sides telling each other its result,
// which must agree before the series records it.
class VersusRounds : protected VersusLockstep {
public:
  // Sends this side's input of the next tick when the lockstep wants it.
  void submitInput(std::uint32_t input);
  // The battle ended here with `result`; the series moves on once the other side's agrees.
  void finishRound(RoundResult result, std::uint64_t checksum);
  // The battles both sides finished and agreed on.
  [[nodiscard]] const Series& series() const { return series_; }
  // Whether this side finished the battle and waits for the other's result.
  [[nodiscard]] bool awaitingResult() const { return localResult_.has_value(); }

protected:
  explicit VersusRounds(net::PeerLink& link) : VersusLockstep{link} {}
  void startSeries(std::int32_t battles) { series_ = Series{battles}; }
  // Whether the series' next battle can start now (the link plays and no battle runs).
  [[nodiscard]] bool roundCanStart() const;
  void heardResult(const RoundOver& over);

private:
  void settleRound();

  Series series_{1};
  std::optional<RoundOver> localResult_;
  std::optional<RoundOver> remoteResult_;
};

} // namespace dwe::game::versus
