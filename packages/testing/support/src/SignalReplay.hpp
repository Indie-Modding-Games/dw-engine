#pragma once

#include <dwe/net/signal.hpp>

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstddef>
#include <deque>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// A transcript of the signaling server (packages/testing/support/signal, recorded by
// apps/versus-signal/test/lobby.test.ts) played back to the game's client: each socket the client
// opens takes the next socket of the transcript, must open its URL, hears what the server said
// and must say what the transcript's client said.
namespace dwe::test_support {

struct SignalStep {
  std::string socket;
  // "open", "hears", "says", "closed" or "gone".
  std::string kind;
  nlohmann::json value;
};

class SignalReplay {
public:
  // The room's code and token in place of the transcript's placeholders.
  static constexpr std::string_view Code = "K7Q2";
  static constexpr std::string_view Token = "0123456789abcdef0123456789abcdef";

  // The transcript `name`, only the sockets `keep` takes (all when empty).
  static SignalReplay load(std::string_view name, bool (*keep)(std::string_view socket) = nullptr) {
    std::ifstream file{std::string{DWE_SIGNAL_TRANSCRIPTS} + "/" + std::string{name}};
    REQUIRE_MESSAGE(file.good(), "no transcript ", name);
    std::ostringstream text;
    text << file.rdbuf();
    const nlohmann::json transcript = nlohmann::json::parse(withRoom(text.str()), nullptr, false);
    REQUIRE(transcript.is_object());
    SignalReplay replay{transcript.at("server").get<std::string>(),
                        transcript.at("compat").get<std::string>()};
    for (const nlohmann::json& step : transcript.at("steps")) {
      replay.add(step, keep);
    }
    return replay;
  }

  [[nodiscard]] const std::string& server() const { return state_->server; }
  [[nodiscard]] const std::string& compat() const { return state_->compat; }
  [[nodiscard]] const std::vector<SignalStep>& steps() const { return state_->steps; }

  // Opens the transcript's next socket; its URL must be the one the transcript opened.
  [[nodiscard]] net::SocketOpener opener() const {
    return [state = state_](const std::string& url) -> std::unique_ptr<net::SignalSocket> {
      return std::make_unique<Socket>(state->openNext(url));
    };
  }

  [[nodiscard]] bool opened(std::string_view socket) const {
    return state_->scripts.contains(std::string{socket});
  }

  // What the server did on a socket: a message it heard, or its closing.
  void deliver(const SignalStep& step) const {
    const auto found = state_->scripts.find(step.socket);
    REQUIRE_MESSAGE(found != state_->scripts.end(), step.socket, " was never opened");
    Script& script = *found->second;
    if (step.kind == "hears") {
      script.inbox.push_back(step.value.dump());
    } else if (step.kind == "closed") {
      script.closed = true;
    }
  }

  // What the client sent on a socket since the last call, as JSON.
  [[nodiscard]] std::vector<nlohmann::json> sent(std::string_view socket) const {
    const auto found = state_->scripts.find(std::string{socket});
    if (found == state_->scripts.end()) {
      return {};
    }
    std::vector<nlohmann::json> out;
    for (const std::string& text : std::exchange(found->second->sent, {})) {
      out.push_back(nlohmann::json::parse(text, nullptr, false));
    }
    return out;
  }

  // Whether two URLs name the same path with the same query, in any order.
  static bool sameUrl(std::string_view left, std::string_view right) {
    return split(left) == split(right);
  }

private:
  struct Script {
    std::deque<std::string> inbox;
    std::vector<std::string> sent;
    bool closed = false;
  };

  struct State {
    std::string server;
    std::string compat;
    std::vector<SignalStep> steps;
    std::map<std::string, std::shared_ptr<Script>> scripts;
    std::size_t nextOpen = 0;

    std::shared_ptr<Script> openNext(const std::string& url) {
      while (nextOpen < steps.size() && steps[nextOpen].kind != "open") {
        ++nextOpen;
      }
      REQUIRE_MESSAGE(nextOpen < steps.size(), "the client opened ", url, " past the transcript");
      const SignalStep& step = steps[nextOpen++];
      CHECK_MESSAGE(sameUrl(url, server + step.value.get<std::string>()), step.socket, " opened ",
                    url, " instead of ", step.value.get<std::string>());
      auto script = std::make_shared<Script>();
      scripts[step.socket] = script;
      return script;
    }
  };

  class Socket final : public net::SignalSocket {
  public:
    explicit Socket(std::shared_ptr<Script> script) : script_{std::move(script)} {}
    void send(std::string text) override { script_->sent.push_back(std::move(text)); }
    std::optional<std::string> receive() override {
      if (script_->inbox.empty()) {
        return std::nullopt;
      }
      std::string text = std::move(script_->inbox.front());
      script_->inbox.pop_front();
      return text;
    }
    [[nodiscard]] net::SocketState state() const override {
      return script_->closed && script_->inbox.empty() ? net::SocketState::Closed
                                                       : net::SocketState::Open;
    }
    void close() override {}

  private:
    std::shared_ptr<Script> script_;
  };

  SignalReplay(std::string server, std::string compat)
      : state_{std::make_shared<State>(State{.server = std::move(server),
                                             .compat = std::move(compat),
                                             .steps = {},
                                             .scripts = {},
                                             .nextOpen = 0})} {}

  void add(const nlohmann::json& step, bool (*keep)(std::string_view socket)) {
    const std::string socket = step.at("socket").get<std::string>();
    if (keep != nullptr && !keep(socket)) {
      return;
    }
    for (const auto& [kind, value] : step.items()) {
      if (kind != "socket") {
        state_->steps.push_back({.socket = socket, .kind = kind, .value = value});
      }
    }
  }

  static std::string withRoom(std::string text) {
    for (const auto& [placeholder, value] : {std::pair{std::string_view{"<code>"}, Code},
                                             std::pair{std::string_view{"<token>"}, Token}}) {
      for (auto at = text.find(placeholder); at != std::string::npos; at = text.find(placeholder)) {
        text.replace(at, placeholder.size(), value);
      }
    }
    return text;
  }

  static std::pair<std::string, std::map<std::string, std::string>> split(std::string_view url) {
    const auto question = url.find('?');
    std::map<std::string, std::string> query;
    std::string_view rest = question == std::string_view::npos ? "" : url.substr(question + 1);
    while (!rest.empty()) {
      const std::string_view pair = rest.substr(0, rest.find('&'));
      const auto equals = pair.find('=');
      query[std::string{pair.substr(0, equals)}] =
          equals == std::string_view::npos ? "" : std::string{pair.substr(equals + 1)};
      rest.remove_prefix(std::min(rest.size(), pair.size() + 1));
    }
    return {std::string{url.substr(0, question)}, std::move(query)};
  }

  std::shared_ptr<State> state_;
};

} // namespace dwe::test_support
