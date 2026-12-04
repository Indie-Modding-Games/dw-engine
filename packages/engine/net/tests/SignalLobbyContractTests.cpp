#include <dwe/net/signal.hpp>

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "SignalReplay.hpp"

using namespace dwe::net;
using dwe::test_support::SignalReplay;
using dwe::test_support::SignalStep;

namespace {

std::string queryValue(std::string_view url, std::string_view name) {
  const std::string key = std::string{name} + "=";
  const auto at = url.find(key);
  return at == std::string_view::npos
             ? std::string{}
             : std::string{url.substr(at + key.size(), url.find('&', at) - at - key.size())};
}

void checkListed(const RoomListing& room, const nlohmann::json& listed) {
  CHECK(room.roomId == listed.at("roomId").get<std::string>());
  CHECK(room.joinCode == listed.at("joinCode").get<std::string>());
  CHECK(room.name == listed.at("name").get<std::string>());
  CHECK(room.message == listed.at("message").get<std::string>());
  CHECK(room.players == listed.at("players").get<int>());
  CHECK(room.capacity == listed.at("capacity").get<int>());
  CHECK(room.createdAt == listed.at("createdAt").get<double>());
  CHECK(room.state == listed.at("state").get<std::string>());
  CHECK(room.phase == listed.at("phase").get<std::string>());
  CHECK(room.hostName == listed.at("hostName").get<std::string>());
  CHECK(room.icon == listed.at("icon").get<std::string>());
  CHECK(room.compat == listed.at("compat").get<std::string>());
  CHECK(room.mode == listed.at("mode").get<std::string>());
}

// Every socket of the transcript played by the game's client side: the host and its seats, the
// guests, the public list, /v1/info and the host's state notices.
class LobbyPlayer {
public:
  explicit LobbyPlayer(const SignalReplay& replay) : replay_{&replay} {}

  void play(const SignalStep& step) {
    CAPTURE(step.socket);
    CAPTURE(step.kind);
    if (step.kind == "open") {
      open(step);
      CHECK(replay_->opened(step.socket));
    } else if (step.kind == "says") {
      says(step);
    } else if (step.kind == "hears" || step.kind == "closed") {
      replay_->deliver(step);
      heard(step);
    }
  }

private:
  void open(const SignalStep& step) {
    const std::string& socket = step.socket;
    const std::string& server = replay_->server();
    const SocketOpener open = replay_->opener();
    if (socket == "info") {
      info_ = std::make_unique<ServerInfoRequest>(open(infoUrl(server)));
    } else if (socket == "host") {
      const PublicHost listing{
          .name = "Mika", .icon = "egg", .compat = replay_->compat(), .mode = "campaign"};
      clients_[socket] =
          std::make_unique<SignalClient>(open(hostUrl(server, listing, MaxRoomSeats)));
    } else if (socket.starts_with("seat-")) {
      const int taken = std::stoi(queryValue(step.value.get<std::string>(), "taken"));
      clients_[socket] = std::make_unique<SignalClient>(
          open(seatUrl(server, host().roomCode(), host().roomToken(), taken)));
    } else if (socket.starts_with("guest-")) {
      clients_[socket] = std::make_unique<SignalClient>(open(joinUrl(server, host().roomCode())));
    } else if (socket.starts_with("list-")) {
      lists_[socket] = std::make_unique<RoomListRequest>(open(roomsUrl(server, replay_->compat())));
    } else if (socket.starts_with("notice-")) {
      const std::string state = socket.substr(std::string_view{"notice-"}.size());
      notices_[socket] = std::make_unique<SignalRequest>(
          open(stateUrl(server, host().roomCode(), host().roomToken(), state)));
    }
  }

  void says(const SignalStep& step) {
    SignalClient& client = *clients_.at(step.socket);
    const std::string type = step.value.at("type");
    if (type == "signal") {
      client.relay(step.value.at("data").dump());
    } else if (type == "done") {
      client.finish();
    } else if (type == "seats") {
      client.tellSeats(SeatsNotice{.taken = step.value.at("taken"),
                                   .playing = step.value.value("playing", false),
                                   .joinable = step.value.value("open", true)});
    }
    CHECK(replay_->sent(step.socket) == std::vector{step.value});
  }

  void heard(const SignalStep& step) {
    if (const auto client = clients_.find(step.socket); client != clients_.end()) {
      heardByClient(*client->second, step);
    } else if (const auto list = lists_.find(step.socket); list != lists_.end()) {
      heardList(*list->second, step);
    } else if (step.socket == "info") {
      info_->poll();
      CHECK(info_->done());
      CHECK(info_->info().value_or(ServerInfo{}).has("public-rooms"));
    } else if (const auto notice = notices_.find(step.socket); notice != notices_.end()) {
      notice->second->poll();
      CHECK(notice->second->done());
      CHECK_FALSE(notice->second->failed());
      CHECK(notice->second->errorReason().empty());
    }
  }

  static void heardByClient(SignalClient& client, const SignalStep& step) {
    client.poll();
    CHECK_FALSE(client.failure().has_value());
    if (step.kind == "closed") {
      CHECK(client.finished());
      return;
    }
    const std::string type = step.value.at("type");
    if (type == "room") {
      CHECK(client.roomCode() == SignalReplay::Code);
      CHECK(client.roomToken() == SignalReplay::Token);
    } else if (type == "peer" || type == "joined") {
      CHECK(client.paired());
    } else if (type == "signal") {
      CHECK(nlohmann::json::parse(client.receive().value_or("null")) == step.value.at("data"));
    }
  }

  static void heardList(RoomListRequest& request, const SignalStep& step) {
    request.poll();
    CHECK(request.done());
    if (step.kind == "closed") {
      return;
    }
    CHECK(request.rooms().has_value());
    const std::vector<RoomListing> listed = request.rooms().value_or(std::vector<RoomListing>{});
    const nlohmann::json& rooms = step.value.at("rooms");
    REQUIRE(listed.size() == rooms.size());
    for (std::size_t i = 0; i < rooms.size(); ++i) {
      checkListed(listed[i], rooms[i]);
    }
  }

  [[nodiscard]] const SignalClient& host() const { return *clients_.at("host"); }

  const SignalReplay* replay_;
  std::unique_ptr<ServerInfoRequest> info_;
  std::map<std::string, std::unique_ptr<SignalClient>> clients_;
  std::map<std::string, std::unique_ptr<RoomListRequest>> lists_;
  std::map<std::string, std::unique_ptr<SignalRequest>> notices_;
};

} // namespace

TEST_CASE("the game's signaling client plays the server's co-op lobby of four, socket by socket") {
  const SignalReplay replay = SignalReplay::load("lobby-transcript.json");
  CHECK(replay.compat() == compatKey("coop", "1.2.0", "0123456789abcdef0123456789"));
  LobbyPlayer player{replay};
  for (const SignalStep& step : replay.steps()) {
    player.play(step);
  }
  CHECK(replay.steps().size() > 80);
}
