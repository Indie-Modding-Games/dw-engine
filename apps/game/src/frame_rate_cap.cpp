#include "frame_rate_cap.hpp"

#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>

#include <algorithm>
#include <string_view>

#include "core/ui/Messages.hpp"
#include "launcher_choices/launcher_choices.hpp"

namespace dwe::app {

FrameRateCap::FrameRateCap(const UserSettings& settings)
    : launcherLimit_(
          effectiveFpsLimit(settings.app.fpsLimit, settings.app.lowPower.value_or(false))) {
  if (launcherLimit_ > 0) {
    core::logInfo("{}", core::formatMessage(messages::FrameLimit, launcherLimit_,
                                            settings.app.lowPower.value_or(false)
                                                ? messages::FrameLimitLowPower
                                                : std::string_view{}));
  }
}

int FrameRateCap::limit(int graphicsLimit) const {
  if (launcherLimit_ <= 0) {
    return graphicsLimit;
  }
  if (graphicsLimit <= 0) {
    return launcherLimit_;
  }
  return std::min(graphicsLimit, launcherLimit_);
}

} // namespace dwe::app
