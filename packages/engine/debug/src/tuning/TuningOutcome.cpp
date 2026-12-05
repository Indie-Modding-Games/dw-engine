#include "TuningOutcome.hpp"

#include <CoreLog.hpp>
#include <DebugMessages.hpp>

#include <utility>

namespace dwe::debug {

bool TuningOutcome::record(const core::Result<void>& outcome, std::string status) {
  if (!outcome) {
    error_ = outcome.error().message;
    core::logWarning("{}", messages::formatMessage(messages::TuningLog, error_));
    return false;
  }
  error_.clear();
  status_ = std::move(status);
  core::logInfo("{}", messages::formatMessage(messages::TuningLog, status_));
  return true;
}

} // namespace dwe::debug
