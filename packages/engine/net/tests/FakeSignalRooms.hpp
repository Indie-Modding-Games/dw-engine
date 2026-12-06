#pragma once

#include <nlohmann/json.hpp>

#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace dwe::net::test {

class FakeSignalSocket;

// What the fake server does, for a test to set.
struct FakeSignalBehaviour {
  // Whether the server answers at all.
  bool reachable = true;
  // A first-protocol server, without /v1/info.
  bool knowsInfo = true;
  // The limits: the next host is refused, the list is refused.
  bool refuseHost = false;
  bool refuseList = false;
  // The relay servers handed out with room and joined (none: no TURN).
  nlohmann::json relays = nlohmann::json::array();
  // Whether the directory takes the «connected» notice (an older server does not).
  bool takesConnected = true;
};

// What the fake server saw, for a test to check.
struct FakeSignalRecord {
  // Rooms both peers said done to.
  std::size_t finishedRooms = 0;
  // Every URL a socket was opened to, in order.
  std::vector<std::string> opened;
  // The host notices the directory took, as "<code> <state>".
  std::vector<std::string> notices;
  // The guests a seated room's host said it holds: with each next seat, then by message.
  std::vector<int> seatsTaken;
  // What the seat notices said of a game under way: "open" or "closed" to new players (#356).
  std::vector<std::string> gamesUnderway;
};

// The rooms of the fake server and the routes that make them: a host gets the next code, a guest
// joins by code, a public room is in the list, a host's next seats come through
// `/v1/host/<code>?token=`.
class FakeSignalRooms {
public:
  struct Room {
    FakeSignalSocket* host = nullptr;
    FakeSignalSocket* guest = nullptr;
    bool listed = false;
    std::string token;
    std::string hostName;
    std::string compat;
    // The directory's phase: open, connected, ready, playing.
    std::string phase = "open";
    std::size_t done = 0;
  };

  explicit FakeSignalRooms(std::vector<std::string> codes) : codes_{std::move(codes)} {}

  // Answers the socket just opened to `url`, as the server's route for it would.
  void route(FakeSignalSocket& socket, const std::string& url, const FakeSignalBehaviour& behaviour,
             FakeSignalRecord& record);
  // A listed room's phase as the directory has it ("" when there is none).
  [[nodiscard]] std::string phaseOf(const std::string& code) const;
  std::map<std::string, Room>& rooms() { return rooms_; }

private:
  struct Seated {
    std::string token;
    int opened = 0;
  };

  void info(FakeSignalSocket& socket, const FakeSignalBehaviour& behaviour) const;
  void list(FakeSignalSocket& socket, const std::string& url, const FakeSignalBehaviour& behaviour);
  void notice(FakeSignalSocket& socket, const std::string& url,
              const FakeSignalBehaviour& behaviour, FakeSignalRecord& record);
  void seat(FakeSignalSocket& socket, const std::string& url, const std::string& code,
            const FakeSignalBehaviour& behaviour, FakeSignalRecord& record);
  void host(FakeSignalSocket& socket, const std::string& url, const FakeSignalBehaviour& behaviour);
  void join(FakeSignalSocket& socket, const std::string& code,
            const FakeSignalBehaviour& behaviour);

  std::vector<std::string> codes_;
  std::size_t next_ = 0;
  std::map<std::string, Seated> seated_;
  std::map<std::string, Room> rooms_;
};

} // namespace dwe::net::test
