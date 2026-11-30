#include <doctest/doctest.h>

#include <optional>

#include "launcher_choices/launcher_choices.hpp"
#include "options.hpp"

namespace dwe::app {

TEST_CASE("only a player's run on a platform with a launcher belongs to it") {
  Options options;
  CHECK(launcherApplies(options, true));
  CHECK_FALSE(launcherApplies(options, false));
  Options given;
  given.contentGiven = true;
  CHECK_FALSE(launcherApplies(given, true));
  Options dev;
  dev.devAssets = true;
  CHECK_FALSE(launcherApplies(dev, true));
  Options scripted;
  scripted.autotest = "route.yaml";
  CHECK_FALSE(launcherApplies(scripted, true));
  Options controlled;
  controlled.control = "tcp:1";
  CHECK_FALSE(launcherApplies(controlled, true));
}

TEST_CASE("the frame limit is 30, 60 or none, and low power caps it at 30") {
  CHECK(fpsLimitChoice(std::nullopt) == FpsNone);
  CHECK(fpsLimitChoice(30) == FpsThirty);
  CHECK(fpsLimitChoice(60) == FpsSixty);
  CHECK(fpsLimitChoice(45) == FpsNone);
  CHECK(effectiveFpsLimit(std::nullopt, false) == FpsNone);
  CHECK(effectiveFpsLimit(60, false) == FpsSixty);
  CHECK(effectiveFpsLimit(std::nullopt, true) == FpsThirty);
  CHECK(effectiveFpsLimit(60, true) == FpsThirty);
  CHECK(effectiveFpsLimit(30, true) == FpsThirty);
}

TEST_CASE("the refresh rate, button size and opacity stay in their ranges") {
  CHECK(refreshRateChoice(std::nullopt) == RefreshAuto);
  CHECK(refreshRateChoice(120) == Refresh120);
  CHECK(refreshRateChoice(90) == RefreshAuto);
  CHECK(touchScalePercent(std::nullopt) == TouchPercentDefault);
  CHECK(touchScalePercent(10) == TouchScaleMin);
  CHECK(touchScalePercent(500) == TouchScaleMax);
  CHECK(touchOpacityPercent(std::nullopt) == TouchOpacityMax);
  CHECK(touchOpacityPercent(0) == TouchOpacityMin);
  CHECK(touchOpacityPercent(250) == TouchOpacityMax);
}

} // namespace dwe::app
