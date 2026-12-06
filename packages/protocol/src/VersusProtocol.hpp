#pragma once

#include <CoreError.hpp>
#include <NetDatagram.hpp>
#include <VersusMessages.hpp>

#include <optional>
#include <span>

namespace dwe::game::versus {

[[nodiscard]] net::Bytes encode(const Message& message);
// Empty for a message of another protocol (co-op, the lockstep's).
[[nodiscard]] core::Result<std::optional<Message>> decode(std::span<const std::uint8_t> bytes);

} // namespace dwe::game::versus
