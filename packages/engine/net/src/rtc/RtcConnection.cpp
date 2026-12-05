#include "rtc/RtcConnection.hpp"

#include <CoreLog.hpp>

#include <nlohmann/json.hpp>
#include <rtc/rtc.h>

#include <string_view>

namespace dwe::net {

namespace {

constexpr std::string_view ControlLabel = "control";
constexpr std::string_view InputsLabel = "inputs";

// The string under `key` of the other peer's JSON message, when it has one.
std::optional<std::string> fieldOf(const nlohmann::json& data, std::string_view key) {
  const auto found = data.find(key);
  if (found == data.end() || !found->is_string()) {
    return std::nullopt;
  }
  return found->get<std::string>();
}

} // namespace

bool RtcConnection::open(const std::vector<std::string>& iceServers, Millis now) {
  openedAt_ = now;
  std::vector<const char*> servers;
  servers.reserve(iceServers.size());
  for (const std::string& server : iceServers) {
    servers.push_back(server.c_str());
  }
  rtcConfiguration configuration{};
  configuration.iceServers = servers.data();
  configuration.iceServersCount = static_cast<int>(servers.size());
  configuration.iceTransportPolicy =
      route_.relayOnly ? RTC_TRANSPORT_POLICY_RELAY : RTC_TRANSPORT_POLICY_ALL;
  connection_.reset(rtcCreatePeerConnection(&configuration));
  if (!connection_.valid()) {
    core::logWarning("versus: cannot make a peer connection ({})", connection_.id());
    return false;
  }
  mailbox_.attachConnection(connection_.id());
  if (route_.hosting) {
    watch(rtcCreateDataChannel(connection_.id(), std::string{ControlLabel}.c_str()));
    rtcDataChannelInit inputs{};
    inputs.reliability.unordered = true;
    inputs.reliability.unreliable = true;
    inputs.reliability.maxRetransmits = 0;
    watch(rtcCreateDataChannelEx(connection_.id(), std::string{InputsLabel}.c_str(), &inputs));
  }
  return true;
}

void RtcConnection::watch(int channel) {
  std::array<char, 32> label{};
  if (rtcGetDataChannelLabel(channel, label.data(), static_cast<int>(label.size())) < 0) {
    return;
  }
  const std::string_view name{label.data()};
  if (name != ControlLabel && name != InputsLabel) {
    return;
  }
  const std::size_t lane = name == ControlLabel ? 0 : 1;
  channels_.at(lane).reset(channel);
  mailbox_.attachChannel(channel, lane);
}

void RtcConnection::takeSignal(const std::string& text) {
  const nlohmann::json data = nlohmann::json::parse(text, nullptr, false);
  if (!data.is_object() || !connection_.valid()) {
    return;
  }
  if (const auto sdp = fieldOf(data, "description"), type = fieldOf(data, "type"); sdp && type) {
    if (rtcSetRemoteDescription(connection_.id(), sdp->c_str(), type->c_str()) < 0) {
      core::logWarning("versus: the other peer's description was refused");
    }
  } else if (const auto candidate = fieldOf(data, "candidate"), mid = fieldOf(data, "mid");
             candidate && mid) {
    if (rtcAddRemoteCandidate(connection_.id(), candidate->c_str(), mid->c_str()) < 0) {
      core::logWarning("versus: a candidate of the other peer was refused");
    }
  }
}

RtcArrivals RtcConnection::poll() {
  RtcMailbox::Drained drained = mailbox_.drain();
  for (const int channel : drained.arrivedChannels) {
    watch(channel);
  }
  everConnected_ = everConnected_ || drained.route == RtcRouteState::Connected;
  return {.toRelay = std::move(drained.toRelay),
          .messages = std::move(drained.messages),
          .open = drained.open,
          .channelClosed = drained.channelClosed,
          .failed = drained.route == RtcRouteState::Failed,
          .closed = drained.route == RtcRouteState::Closed};
}

bool RtcConnection::send(std::size_t lane, std::span<const std::uint8_t> message) {
  const int channel = channels_.at(lane).id();
  if (channel < 0) {
    return false;
  }
  if (rtcSendMessage(channel, reinterpret_cast<const char*>(message.data()),
                     static_cast<int>(message.size())) < 0) {
    core::logWarning("versus: cannot send to the other peer");
    return true;
  }
  return false;
}

} // namespace dwe::net
