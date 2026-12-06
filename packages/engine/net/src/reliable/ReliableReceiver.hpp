#pragma once

#include <NetDatagram.hpp>

#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <span>

namespace dwe::net {

// The receiving side of a reliable channel: the messages that came, held until they can be handed
// on in order.
class ReliableReceiver {
public:
  // A data message arrived; it is kept unless it is old or too far ahead.
  void accept(std::uint32_t sequence, std::span<const std::uint8_t> payload);
  // The next message in order, if it arrived.
  std::optional<Bytes> receive();
  // The acknowledgement to send: the last message in order, and a mask of those after it that came.
  [[nodiscard]] std::uint32_t acknowledged() const { return nextExpected_ - 1; }
  [[nodiscard]] std::uint32_t mask() const;
  // Data came since the last acknowledgement went.
  [[nodiscard]] bool ackOwed() const { return ackOwed_; }
  void acknowledgementSent() { ackOwed_ = false; }

private:
  std::uint32_t nextExpected_ = 1;
  std::map<std::uint32_t, Bytes> early_;
  std::deque<Bytes> inbox_;
  bool ackOwed_ = false;
};

} // namespace dwe::net
