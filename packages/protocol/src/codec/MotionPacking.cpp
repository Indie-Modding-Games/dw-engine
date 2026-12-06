#include "codec/MotionPacking.hpp"

namespace dwe::game::coop {

namespace {

constexpr std::uint8_t ActionBit = 0x80;
constexpr std::uint8_t MotionBits = 0x03;
constexpr int TeleportShift = 2;

} // namespace

void putMotion(net::WireWriter& out, Motion motion, const std::optional<ActionClip>& action,
               std::uint8_t teleports) {
  const auto byte = static_cast<std::uint8_t>(static_cast<std::uint8_t>(motion) |
                                              ((teleports % TeleportWrap) << TeleportShift) |
                                              (action ? ActionBit : std::uint8_t{0}));
  out.put(byte);
  if (action) {
    out.put(action->clip).put(action->starts);
  }
}

bool getMotion(net::WireReader& in, Motion& motion, std::optional<ActionClip>& action,
               std::uint8_t* teleports) {
  const auto byte = in.get<std::uint8_t>();
  auto value = static_cast<std::uint8_t>(byte & ~ActionBit);
  if (teleports != nullptr) {
    *teleports = static_cast<std::uint8_t>(value >> TeleportShift);
    value &= MotionBits;
  }
  if ((byte & ActionBit) != 0) {
    action = ActionClip{.clip = in.get<std::uint16_t>(), .starts = in.get<std::uint8_t>()};
  }
  motion = static_cast<Motion>(value);
  return value <= static_cast<std::uint8_t>(Motion::Run);
}

} // namespace dwe::game::coop
