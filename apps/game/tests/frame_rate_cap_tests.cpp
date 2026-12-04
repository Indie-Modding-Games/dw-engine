#include <doctest/doctest.h>

#include "frame_rate_cap.hpp"
#include "launcher_choices/launcher_choices.hpp"
#include "core/settings/UserSettings.hpp"

namespace dwe::app {

TEST_CASE("the launcher's frame limit and the graphics options' keep the stricter") {
  CHECK(FrameRateCap{UserSettings{}}.limit(0) == 0);
  CHECK(FrameRateCap{UserSettings{}}.limit(60) == 60);
  UserSettings lowPower;
  lowPower.lowPower = true;
  const FrameRateCap capped{lowPower};
  CHECK(capped.limit(0) == FpsThirty);
  CHECK(capped.limit(60) == FpsThirty);
  CHECK(capped.limit(20) == 20);
}

} // namespace dwe::app
