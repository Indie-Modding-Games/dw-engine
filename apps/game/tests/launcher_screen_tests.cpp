// The Android game's start decisions (launcher_screen.hpp): which runs belong to the launcher, the
// launcher's choices kept in the settings file, and the phone options the game applies.

#include <doctest/doctest.h>

#include <optional>
#include <string>

#include "launcher_screen.hpp"
#include "options.hpp"
#include "user_settings.hpp"

namespace dwe::app {

TEST_CASE("only a normal run on a platform with a launcher shows it") {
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

TEST_CASE("the download-when-notified choice survives the settings file") {
  UserSettings settings;
  settings.launcherDownloadOnNotice = false;
  const auto text = formatUserSettings(settings);
  REQUIRE(text.has_value());
  const auto read = parseUserSettings(*text);
  REQUIRE_MESSAGE(read.has_value(), read.error().message);
  CHECK(read->launcherDownloadOnNotice == std::optional<bool>{false});
}

TEST_CASE("the auto start choice survives a write and a read of the settings") {
  UserSettings settings;
  settings.launcherAutoStart = true;
  const auto text = formatUserSettings(settings);
  REQUIRE(text.has_value());
  const auto read = parseUserSettings(*text);
  REQUIRE_MESSAGE(read.has_value(), read.error().message);
  CHECK(read->launcherAutoStart == std::optional<bool>{true});
  const auto empty = formatUserSettings(UserSettings{});
  REQUIRE(empty.has_value());
  CHECK_FALSE(empty->contains("launcher_auto_start"));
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

TEST_CASE("the frame loop waits out what is left of a frame's time") {
  CHECK(frameWaitSeconds(0, 0.001) == doctest::Approx(0.0));
  CHECK(frameWaitSeconds(30, 0.010) == doctest::Approx(1.0 / 30.0 - 0.010));
  CHECK(frameWaitSeconds(60, 0.050) == doctest::Approx(0.0));
}

TEST_CASE("the refresh rate, button size and opacity stay in their ranges") {
  CHECK(refreshRateChoice(std::nullopt) == RefreshAuto);
  CHECK(refreshRateChoice(120) == Refresh120);
  CHECK(refreshRateChoice(90) == RefreshAuto);
  CHECK(touchScalePercent(std::nullopt) == 100);
  CHECK(touchScalePercent(10) == TouchScaleMin);
  CHECK(touchScalePercent(500) == TouchScaleMax);
  CHECK(touchOpacityPercent(std::nullopt) == TouchOpacityMax);
  CHECK(touchOpacityPercent(0) == TouchOpacityMin);
  CHECK(touchOpacityPercent(250) == TouchOpacityMax);
}

} // namespace dwe::app
