#include <TempFolder.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>

#include "autotest/AutotestRoute.hpp"
#include "core/settings/UserConfig.hpp"
#include "options.hpp"

namespace dwe::app {
namespace {

using RouteStepKind = AutotestStep::Kind;

constexpr std::string_view Route = R"(name: sample
device: keyboard
main_menu: true
new_game_rules: true
names: {player: Ann, partner: Agu}
steps:
  - walk_to: {trigger: 3, walk: true, encounters: win, stop_on_warp: true, timeout: 30}
  - wait: {seconds: 2, ticks: 5, confirm: true, win_after: 4, map: town, setting: {battle.phase: end}}
  - repeat: {times: 2, steps: [{tap: {key: return}}]}
  - when: {shown: battle, steps: [{click: {window: [10, 20]}}, {hold: {keys: [w, a], ticks: 6}}]}
  - expect_range: {partner.hp: [1, 9], timeout: 3}
  - resize: [800, 600]
  - menu_select: options
  - expect_change: {bag.count: down}
)";

TEST_CASE("autotest route: a route's start and steps read as written") {
  const auto route = parseAutotestRoute(Route);
  REQUIRE_MESSAGE(route.has_value(), route.error().message);
  CHECK(route->name == "sample");
  CHECK(route->start.mainMenu);
  CHECK(route->start.newGameRules);
  CHECK(route->start.names.value_or(session::NewGameChoice{}).partnerName == "Agu");
  REQUIRE(route->steps.size() == 11);

  const AutotestStep& walk = route->steps[0];
  CHECK(walk.kind == RouteStepKind::WalkTo);
  CHECK(walk.walkTo.trigger == 3);
  CHECK(walk.walkTo.walk);
  CHECK(walk.walkTo.encounters);
  CHECK(walk.walkTo.winEncounters);
  CHECK(walk.walkTo.stopOnWarp);
  CHECK(walk.timeout == doctest::Approx(30.0));

  const AutotestStep& wait = route->steps[1];
  CHECK(wait.kind == RouteStepKind::Wait);
  CHECK(wait.wait.seconds == doctest::Approx(2.0));
  CHECK(wait.ticks == 5);
  CHECK(wait.wait.confirm);
  CHECK(wait.wait.winAfter == doctest::Approx(4.0));
  CHECK(wait.until.map == "town");
  CHECK(wait.until.setting.value_or(std::pair<std::string, std::string>{}).second == "end");
}

TEST_CASE("autotest route: repeat copies its steps and when guards the block after it") {
  const auto route = parseAutotestRoute(Route);
  REQUIRE_MESSAGE(route.has_value(), route.error().message);
  CHECK(route->steps[2].kind == RouteStepKind::Tap);
  CHECK(route->steps[3].kind == RouteStepKind::Tap);
  CHECK(route->steps[2].text == "return");

  const AutotestStep& when = route->steps[4];
  CHECK(when.kind == RouteStepKind::When);
  CHECK(when.block == 2);
  CHECK(when.until.shown == "battle");
  CHECK(route->steps[5].kind == RouteStepKind::Click);
  CHECK(route->steps[5].windowPoint);
  CHECK(route->steps[5].point.value_or(glm::vec2{0.0F}).y == doctest::Approx(20.0F));
  CHECK(route->steps[6].kind == RouteStepKind::Hold);
  CHECK(route->steps[6].keys.size() == 2);
  CHECK(route->steps[6].ticks == 6);
}

TEST_CASE("autotest route: the checks keep their names, bounds and timeouts") {
  const auto route = parseAutotestRoute(Route);
  REQUIRE_MESSAGE(route.has_value(), route.error().message);
  const AutotestStep& range = route->steps[7];
  CHECK(range.name == "partner.hp");
  CHECK(range.range.low == doctest::Approx(1.0));
  CHECK(range.range.high == doctest::Approx(9.0));
  CHECK(range.timeout == doctest::Approx(3.0));
  CHECK(route->steps[8].size.width == 800);
  CHECK(route->steps[9].timeout == doctest::Approx(20.0));
  CHECK(route->steps[10].kind == RouteStepKind::ExpectChange);
  CHECK(route->steps[10].text == "down");
}

TEST_CASE("autotest route: a start option without the one it needs is an error") {
  const auto route = parseAutotestRoute("name: a\ndevice: mouse\nboot_screen: true\nsteps: []\n");
  REQUIRE_FALSE(route.has_value());
  CHECK(route.error().message.find("boot_screen needs main_menu: true") != std::string::npos);
}

TEST_CASE("autotest route: an unknown step or device is an error") {
  CHECK_FALSE(parseAutotestRoute("name: a\ndevice: keyboard\nsteps: [{fly: 1}]\n").has_value());
  CHECK_FALSE(parseAutotestRoute("name: a\ndevice: pen\nsteps: []\n").has_value());
  CHECK_FALSE(isAutotestStepName("when_not"));
  CHECK(isAutotestStepName("walk_to"));
}

TEST_CASE("autotest route: a step or route that is not a mapping is an error, not a crash") {
  CHECK_FALSE(parseAutotestRoute("name: a\ndevice: keyboard\nsteps: [{tap: down}]\n").has_value());
  CHECK_FALSE(parseAutotestRoute("name: a\ndevice: keyboard\nsteps: [{wait: 1}]\n").has_value());
  CHECK_FALSE(parseAutotestRoute("name: a\ndevice: keyboard\nsteps: [{when: 1}]\n").has_value());
  CHECK_FALSE(parseAutotestRoute("- name\n").has_value());
}

TEST_CASE("autotest route: settings names the settings file the run starts with") {
  const auto route =
      parseAutotestRoute("name: a\ndevice: keyboard\nsettings: bits.yaml\nsteps: []\n");
  REQUIRE(route.has_value());
  CHECK(route->start.settings == std::filesystem::path{"bits.yaml"});
  CHECK_FALSE(parseAutotestRoute("name: a\ndevice: keyboard\nsteps: []\n")->start.settings);
}

TEST_CASE("autotest route: the settings file is read and never kept") {
  const test_support::TempFolder folder;
  folder.write("settings.yaml", "hd_scenery: false\n");
  const UserConfig config = UserConfig::readOnly(Options{}, folder.path() / "settings.yaml");
  CHECK(config.settings.graphics.hdScenery == false);
  CHECK_FALSE(config.file.has_value());
}

TEST_CASE("autotest route: every route in the repository reads") {
  std::size_t routes = 0;
  for (const auto& entry : std::filesystem::recursive_directory_iterator{DWE_AUTOTEST_ROUTES_DIR}) {
    if (entry.path().extension() != ".yaml") {
      continue;
    }
    std::ifstream file{entry.path(), std::ios::binary};
    const std::string text{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
    const auto route = parseAutotestRoute(text);
    CHECK_MESSAGE(route.has_value(), entry.path().string());
    ++routes;
  }
  CHECK(routes > 100);
}

} // namespace
} // namespace dwe::app
