#include "process_backend.hpp"

#include <dwe/core/message.hpp>

#include "../messages.hpp"

namespace dwe::platform {

std::optional<int> ProcessBackend::end() {
  kill();
  return wait(WaitMode::Block);
}

void ProcessBackend::endIfRunning() {
  if (!wait(WaitMode::Poll)) {
    end();
  }
}

std::unexpected<core::Error> ProcessBackend::startFailure(std::span<const std::string> arguments,
                                                          std::string_view reason) {
  return core::fail(core::formatMessage(messages::CannotStartProcess, arguments.front(), reason));
}

} // namespace dwe::platform
