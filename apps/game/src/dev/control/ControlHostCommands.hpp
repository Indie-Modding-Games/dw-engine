#pragma once

#include <dwe/core/error.hpp>

#include <string>

#include "ControlHost.hpp"
#include "ControlReplyFields.hpp"

namespace dwe::app {

// The requests the game answers itself (state, script, place, battle, load, trace and the map
// editor's): what the host did as the reply's fields, or why it could not. `held` is the held
// keys' names as JSON, for the status a load replies with.
[[nodiscard]] core::Result<std::string> hostReply(const ControlHost& host,
                                                  const ControlRequest& request,
                                                  const ControlPace& pace, const std::string& held);

} // namespace dwe::app
