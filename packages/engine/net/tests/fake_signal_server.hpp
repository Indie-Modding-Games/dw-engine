#pragma once

#include <NetSignal.hpp>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "FakeSignalRooms.hpp"
#include "FakeSignalSocket.hpp"

namespace dwe::net::test {

// The signaling server's rooms (services/versus-signal) in one process, for the tests: a host
// gets the next code of `codes`, a guest joins by code, and until both say done each one's
// "signal" messages go to the other. A room of more than two seats takes its host's next seats
// (`/v1/host/<code>?token=`): each seat is a pair of its own here, keyed "<code>/<n>".
// What it does is set through its behaviour fields and what it saw is read from its record.
class FakeSignalServer : public FakeSignalBehaviour, public FakeSignalRecord {
public:
  explicit FakeSignalServer(std::vector<std::string> codes = {"K7Q2", "M4XP"})
      : rooms_{std::move(codes)} {}

  // What libdatachannel's WebSocket would be: give it to RtcPeerLink as its SocketOpener.
  std::unique_ptr<SignalSocket> open(const std::string& url) {
    auto socket = std::make_unique<FakeSignalSocket>(rooms_, *this);
    opened.push_back(url);
    rooms_.route(*socket, url, *this, *this);
    return socket;
  }

  // A listed room's phase as the directory has it ("" when there is none).
  [[nodiscard]] std::string phaseOf(const std::string& code) const { return rooms_.phaseOf(code); }

private:
  FakeSignalRooms rooms_;
};

inline SocketOpener openerOf(FakeSignalServer& server) {
  return [&server](const std::string& url) { return server.open(url); };
}

} // namespace dwe::net::test
