#pragma once

#include <NetSignal.hpp>
#include <PeerLink.hpp>

#include <nlohmann/json.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace dwe::net {

// The string under `key` of a JSON object; empty when it is missing or of another type.
std::string textOf(const nlohmann::json& value, const char* key);
// Why a server's error message says the room cannot go on.
PeerFailure failureOf(std::string_view reason);
// The relay servers a `room` or `joined` message hands out.
std::vector<IceServer> iceServersOf(const nlohmann::json& message);

} // namespace dwe::net
