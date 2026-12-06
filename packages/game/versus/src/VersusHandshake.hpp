#pragma once

#include <PeerLink.hpp>
#include <VersusProtocol.hpp>
#include <VersusSeries.hpp>

#include <optional>

namespace dwe::game::versus {

struct LinkTimeouts {
  // How long a guest waits for the host's answer once the connection is open.
  net::Millis answer{10000};
  // How long either waits with nothing from the other once they talk.
  net::Millis silence{8000};
};

// Who each side is and the series they agree on: the guest says hello, the host checks the
// protocol, the game version and the content hash and welcomes it with the series.
class VersusHandshake {
public:
  [[nodiscard]] Side side() const { return side_; }
  // Once both know it.
  [[nodiscard]] const std::optional<SeriesSetup>& setup() const { return setup_; }
  [[nodiscard]] const std::optional<Identity>& peer() const { return peer_; }

protected:
  VersusHandshake(Side side, Identity identity, LinkTimeouts timeouts);
  [[nodiscard]] const Identity& identity() const { return identity_; }
  [[nodiscard]] const LinkTimeouts& timeouts() const { return timeouts_; }
  void agree(const SeriesSetup& setup) { setup_ = setup; }
  // Learns the other side's identity; what the two disagree on, if anything.
  std::optional<LeaveReason> meet(const Identity& other);
  // The connection is open (the first time counts, for the answer timeout).
  void markOpen(net::Millis now);
  [[nodiscard]] bool answerOverdue(net::Millis now) const;

private:
  Side side_;
  Identity identity_;
  LinkTimeouts timeouts_;
  std::optional<SeriesSetup> setup_;
  std::optional<Identity> peer_;
  std::optional<net::Millis> opened_;
};

} // namespace dwe::game::versus
