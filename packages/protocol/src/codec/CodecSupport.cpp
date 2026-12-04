#include "codec/CodecSupport.hpp"

namespace dwe::protocol {

bool getFlag(net::WireReader& in, bool& value) {
  const auto byte = in.get<std::uint8_t>();
  value = byte == 1;
  return in.ok() && byte <= 1;
}

void putBits(net::WireWriter& out, const std::vector<bool>& bits) {
  out.put(static_cast<std::uint16_t>(bits.size()));
  std::uint8_t byte = 0;
  for (std::size_t at = 0; at < bits.size(); ++at) {
    if (bits[at]) {
      byte = static_cast<std::uint8_t>(byte | (1U << (at % 8)));
    }
    if (at % 8 == 7 || at + 1 == bits.size()) {
      out.put(byte);
      byte = 0;
    }
  }
}

bool getBits(net::WireReader& in, std::vector<bool>& bits, std::size_t most) {
  const std::size_t count = in.get<std::uint16_t>();
  if (!in.ok() || count > most) {
    return false;
  }
  bits.clear();
  bits.reserve(count);
  while (bits.size() < count && in.ok()) {
    const auto byte = in.get<std::uint8_t>();
    for (std::size_t bit = 0; bit < 8 && bits.size() < count; ++bit) {
      bits.push_back(((byte >> bit) & 1U) != 0);
    }
  }
  return in.ok();
}

} // namespace dwe::protocol
