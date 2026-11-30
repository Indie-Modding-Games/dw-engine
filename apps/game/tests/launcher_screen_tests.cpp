// The Android launcher's decisions (launcher_screen.hpp): the main button's state, when the start
// screen is skipped, which runs have a launcher at all, and the auto start choice in the settings.

#include <doctest/doctest.h>

#include <optional>
#include <string>

#include "launcher_screen.hpp"
#include "options.hpp"
#include "user_settings.hpp"

namespace dwe::app {

TEST_CASE("the launcher's main button follows the content's state") {
  CHECK(launcherState(false, false, false) == LauncherState::Install);
  // Not installed wins over any flag: there is nothing to update.
  CHECK(launcherState(false, true, true) == LauncherState::Install);
  CHECK(launcherState(true, false, false) == LauncherState::Play);
  CHECK(launcherState(true, true, false) == LauncherState::Update);
  CHECK(launcherState(true, false, true) == LauncherState::Update);
}

TEST_CASE("this phase offers no content update") {
  CHECK_FALSE(contentUpdateAvailable());
}

TEST_CASE("auto start skips the screen only for a game that can be played") {
  CHECK(launcherSkipsScreen(LauncherState::Play, true));
  CHECK_FALSE(launcherSkipsScreen(LauncherState::Play, false));
  CHECK_FALSE(launcherSkipsScreen(LauncherState::Install, true));
  CHECK_FALSE(launcherSkipsScreen(LauncherState::Update, true));
}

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

TEST_CASE("the pad's hints name its own buttons") {
  using platform::GamepadFamily;
  CHECK(acceptButtonName(GamepadFamily::Xbox) == "A");
  CHECK(backButtonName(GamepadFamily::Xbox) == "B");
  CHECK(acceptButtonName(GamepadFamily::PlayStation) == "Cross");
  CHECK(backButtonName(GamepadFamily::PlayStation) == "Circle");
  CHECK(acceptButtonName(GamepadFamily::Nintendo) == "B");
  CHECK(backButtonName(GamepadFamily::Nintendo) == "A");
}

TEST_CASE("a window taller than wide gets the stacked layout") {
  CHECK(launcherLayout(2092.0F, 1080.0F) == LauncherLayout::Wide);
  CHECK(launcherLayout(1840.0F, 2208.0F) == LauncherLayout::Tall);
  CHECK(launcherLayout(1000.0F, 1000.0F) == LauncherLayout::Wide);
}

TEST_CASE("LB and RB wrap around the sections") {
  CHECK(cycleSection(0, 5, 1) == 1);
  CHECK(cycleSection(4, 5, 1) == 0);
  CHECK(cycleSection(0, 5, -1) == 4);
  CHECK(cycleSection(2, 2, -1) == 1);
  CHECK(cycleSection(3, 0, 1) == 0);
}

TEST_CASE("the channel is stable unless beta was chosen") {
  CHECK(launcherChannel(std::nullopt) == "stable");
  CHECK(launcherChannel(std::optional<std::string>{"beta"}) == "beta");
  CHECK(launcherChannel(std::optional<std::string>{"nightly"}) == "stable");
}

TEST_CASE("the install steps fall into four phases in order") {
  CHECK(installPhase("") == 0);
  CHECK(installPhase("identify") == 0);
  CHECK(installPhase("read") == 0);
  CHECK(installPhase("extract") == 1);
  CHECK(installPhase("write") == 1);
  CHECK(installPhase("check") == 2);
  CHECK(installPhase("upscale") == 3);
  CHECK(installPhase("cook") == 3);
  CHECK(installPhase("pack") == 3);
  CHECK(installPhase("done") == 3);
}

TEST_CASE("the menu button is the face button above") {
  using platform::GamepadFamily;
  CHECK(menuButtonName(GamepadFamily::Xbox) == "Y");
  CHECK(menuButtonName(GamepadFamily::PlayStation) == "Triangle");
  CHECK(menuButtonName(GamepadFamily::Nintendo) == "X");
}

TEST_CASE("the download-when-notified and channel choices survive the settings file") {
  UserSettings settings;
  settings.launcherDownloadOnNotice = false;
  settings.launcherChannel = "beta";
  const auto text = formatUserSettings(settings);
  REQUIRE(text.has_value());
  const auto read = parseUserSettings(*text);
  REQUIRE_MESSAGE(read.has_value(), read.error().message);
  CHECK(read->launcherDownloadOnNotice == std::optional<bool>{false});
  CHECK(read->launcherChannel == std::optional<std::string>{"beta"});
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

TEST_CASE("the refresh rate, button size, opacity and text size stay in their ranges") {
  CHECK(refreshRateChoice(std::nullopt) == RefreshAuto);
  CHECK(refreshRateChoice(120) == Refresh120);
  CHECK(refreshRateChoice(90) == RefreshAuto);
  CHECK(touchScalePercent(std::nullopt) == 100);
  CHECK(touchScalePercent(10) == TouchScaleMin);
  CHECK(touchScalePercent(500) == TouchScaleMax);
  CHECK(touchOpacityPercent(std::nullopt) == TouchOpacityMax);
  CHECK(touchOpacityPercent(0) == TouchOpacityMin);
  CHECK(touchOpacityPercent(250) == TouchOpacityMax);
  CHECK(textSizeStep(std::nullopt) == TextSizeNormal);
  CHECK(textSizeStep(-3) == 0);
  CHECK(textSizeStep(9) == TextSizeSteps - 1);
  CHECK(textSizeFactor(TextSizeNormal) == doctest::Approx(1.0F));
  CHECK(textSizeFactor(0) < 1.0F);
  CHECK(textSizeFactor(2) > 1.0F);
}

TEST_CASE("the release notes show until the player dismisses this version's") {
  CHECK(showReleaseNotes(std::nullopt, "0.1.0"));
  CHECK(showReleaseNotes(std::string{"0.0.9"}, "0.1.0"));
  CHECK_FALSE(showReleaseNotes(std::string{"0.1.0"}, "0.1.0"));
  CHECK_FALSE(showReleaseNotes(std::nullopt, ""));
}

TEST_CASE("the notification row asks, then points to the system settings after a refusal") {
  CHECK(notificationStep(true, false) == NotificationStep::Allowed);
  CHECK(notificationStep(true, true) == NotificationStep::Allowed);
  CHECK(notificationStep(false, false) == NotificationStep::Ask);
  CHECK(notificationStep(false, true) == NotificationStep::OpenSettings);
  CHECK(explainsNotifications(true, false));
  CHECK_FALSE(explainsNotifications(true, true));
  CHECK_FALSE(explainsNotifications(false, false));
}

} // namespace dwe::app
