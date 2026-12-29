#include <doctest/doctest.h>

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "SignalReplay.hpp"
#include "online/rooms/OnlineSignalDirectory.hpp"

using namespace dwe::app;
using dwe::test_support::SignalReplay;
using dwe::test_support::SignalStep;

namespace {

bool directorySocket(std::string_view socket) {
  return socket == "info" || socket.starts_with("list-");
}

// The rooms the list showed after each snapshot of the transcript, by its socket.
std::map<std::string, std::vector<RoomListing>> playDirectory(const SignalReplay& replay) {
  SignalRoomDirectory directory{replay.server(), replay.opener(),
                                [&replay] { return replay.compat(); }};
  std::map<std::string, std::vector<RoomListing>> shown;
  for (const SignalStep& step : replay.steps()) {
    CAPTURE(step.socket);
    if (step.kind == "open") {
      if (!replay.opened(step.socket)) {
        directory.refresh(0.0);
      }
      CHECK(replay.opened(step.socket));
      continue;
    }
    replay.deliver(step);
    directory.tick(0.0);
    if (step.kind == "hears" && step.socket != "info") {
      CHECK(directory.state() == DirectoryState::Ready);
      shown[step.socket].assign(directory.rooms().begin(), directory.rooms().end());
    }
  }
  return shown;
}

} // namespace

TEST_CASE(
    "the room list follows the server's co-op lobby: open, filling, a seat freed, in progress, gone") {
  const SignalReplay replay = SignalReplay::load("lobby-transcript.json", directorySocket);
  const auto shown = playDirectory(replay);
  REQUIRE(shown.size() == 6);

  const std::vector<RoomListing>& open = shown.at("list-open");
  REQUIRE(open.size() == 1);
  CHECK(open[0].joinCode == SignalReplay::Code);
  CHECK(open[0].roomId == SignalReplay::Code);
  CHECK(open[0].hostName == "Mika");
  CHECK(open[0].name.empty());
  CHECK(open[0].message == "Waiting for players");
  CHECK(open[0].mode == "campaign");
  CHECK(open[0].players == 1);
  CHECK(open[0].capacity == MaxRoomPlayers);
  CHECK(open[0].state == ListingState::Waiting);

  REQUIRE(shown.at("list-two-guests").size() == 1);
  CHECK(shown.at("list-two-guests")[0].players == 3);
  CHECK(hasSeat(shown.at("list-two-guests")[0]));
  REQUIRE(shown.at("list-guest-left").size() == 1);
  CHECK(shown.at("list-guest-left")[0].players == 2);

  const std::vector<RoomListing>& playing = shown.at("list-in-progress");
  REQUIRE(playing.size() == 1);
  CHECK(playing[0].state == ListingState::InProgress);
  CHECK(playing[0].message == "Game in progress");
  CHECK(hasSeat(playing[0]));

  CHECK(shown.at("list-closed-to-new").empty());
  CHECK(shown.at("list-after-close").empty());
}
