#include <NetWire.hpp>
#include <ReliableChannel.hpp>

#include <format>

#include "reliable/ReliableLimits.hpp"

namespace dwe::net {

namespace {

// "DW" and the channel's format: a datagram without them is not ours.
constexpr std::uint16_t Magic = 0x5744;
constexpr std::uint8_t Format = 1;
constexpr std::uint8_t DataKind = 1;
constexpr std::uint8_t AckKind = 2;

} // namespace

ReliableChannel::ReliableChannel(DatagramLink& link, ChannelOptions options)
    : link_{&link}, options_{options}, sender_{options.resendAfter} {}

core::Result<void> ReliableChannel::send(std::span<const std::uint8_t> message) {
  if (message.size() > MaxMessage) {
    return core::fail(std::format("a network message of {} bytes is over the {} a datagram holds",
                                  message.size(), MaxMessage));
  }
  sender_.queue(message);
  return {};
}

void ReliableChannel::poll(Millis now) {
  while (std::optional<Bytes> datagram = link_->receive()) {
    take(*datagram, now);
  }
  const bool sentData = sender_.transmitDue(now, [&](std::uint32_t sequence, const Bytes& message) {
    sendDatagram(sequence, message, now);
  });
  if (!sentData && (receiver_.ackOwed() || now - lastSent_ >= options_.keepAliveEvery)) {
    sendDatagram(std::nullopt, {}, now);
  }
}

void ReliableChannel::sendDatagram(std::optional<std::uint32_t> sequence,
                                   std::span<const std::uint8_t> payload, Millis now) {
  WireWriter out;
  out.put(Magic)
      .put(Format)
      .put(sequence ? DataKind : AckKind)
      .put(receiver_.acknowledged())
      .put(receiver_.mask());
  if (sequence) {
    out.put(*sequence).put(payload);
  } else {
    out.put(std::uint32_t{0});
  }
  link_->send(out.bytes());
  lastSent_ = now;
  receiver_.acknowledgementSent();
}

void ReliableChannel::take(std::span<const std::uint8_t> datagram, Millis now) {
  WireReader in{datagram};
  const auto magic = in.get<std::uint16_t>();
  const auto format = in.get<std::uint8_t>();
  const auto kind = in.get<std::uint8_t>();
  const auto ack = in.get<std::uint32_t>();
  const auto mask = in.get<std::uint32_t>();
  const auto sequence = in.get<std::uint32_t>();
  if (!in.ok() || magic != Magic || format != Format || (kind != DataKind && kind != AckKind)) {
    return;
  }
  lastHeard_ = now;
  sender_.acknowledged(ack, mask);
  if (kind == DataKind) {
    receiver_.accept(sequence, in.rest());
  }
}

} // namespace dwe::net
