// Free exploration's chooser (apps/docs/architecture/script-warps.md): it opens on the page of the
// story's place with the focus on staying, so confirming without looking never changes the map.

#include <InputKeys.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "game_pack_fixture.hpp"

namespace dwe::ui {
namespace {

using fixture::Screen;

constexpr std::string_view Chooser = "destination_choice";

bool sent(const std::vector<UiCommand>& commands, std::string_view name) {
  return std::ranges::any_of(commands,
                             [name](const UiCommand& command) { return command.name == name; });
}

// Two places, the story's the first.
void openDestinations(Screen& screen) {
  screen.ui->setSetting("exploration_places", 2.0);
  screen.ui->setSetting("exploration_story", 0.0);
  for (const int place : {0, 1}) {
    screen.ui->setSetting(std::format("exploration_place_name.{}", place), std::string{});
    screen.ui->setSetting(std::format("exploration_place_map.{}", place),
                          std::format("map{}", place));
  }
  screen.ui->show(Chooser, true);
  screen.frames();
  std::ignore = screen.ui->takeCommands();
}

} // namespace

TEST_CASE("the destination chooser starts on staying: confirming at once stays on the map") {
  for (const std::string_view skin : {"original", "modern"}) {
    CAPTURE(skin);
    Screen screen{Chooser};
    screen.skin(skin);
    openDestinations(screen);
    CHECK(screen.ui->focusedElementId(Chooser) == "stay");
    screen.press(input::keys::Return);
    screen.frames();
    const std::vector<UiCommand> commands = screen.ui->takeCommands();
    CHECK(sent(commands, "stay_here"));
    CHECK_FALSE(sent(commands, "choose_destination"));
  }
}

TEST_CASE("from staying, down reaches the story's place and confirming takes it") {
  Screen screen{Chooser};
  openDestinations(screen);
  screen.press(input::keys::Down);
  screen.frames();
  CHECK(screen.ui->focusedElementId(Chooser) == "place-1");
  screen.press(input::keys::Return);
  screen.frames();
  const std::vector<UiCommand> commands = screen.ui->takeCommands();
  CHECK(std::ranges::any_of(commands, [](const UiCommand& command) {
    return command.name == "choose_destination" && command.value == UiValue{0.0};
  }));
  CHECK_FALSE(sent(commands, "stay_here"));
}

TEST_CASE("a place shows its map id only when another place has the same name") {
  Screen screen{Chooser};
  const std::vector<std::pair<std::string_view, std::string_view>> places{
      {"world_map.title", "map0"},
      {"world_map.title", "map1"},
      {"world_map.legend_here", "map2"},
      {"", "map3"}};
  screen.ui->setSetting("exploration_places", static_cast<double>(places.size()));
  screen.ui->setSetting("exploration_story", -1.0);
  for (std::size_t place = 0; place < places.size(); ++place) {
    screen.ui->setSetting(std::format("exploration_place_name.{}", place),
                          std::string{places[place].first});
    screen.ui->setSetting(std::format("exploration_place_map.{}", place),
                          std::string{places[place].second});
  }
  screen.ui->show(Chooser, true);
  screen.frames();
  CHECK(screen.ui->elementText(Chooser, "place-1-name") == "Island map (map0)");
  CHECK(screen.ui->elementText(Chooser, "place-2-name") == "Island map (map1)");
  CHECK(screen.ui->elementText(Chooser, "place-3-name") == "You are here");
  CHECK(screen.ui->elementText(Chooser, "place-4-name") == "map3");
}

TEST_CASE("the chooser says it comes from the developer menu and where to turn it off") {
  Screen screen{Chooser};
  openDestinations(screen);
  const std::string subtitle = screen.ui->elementText(Chooser, "subtitle");
  CHECK(subtitle.find("developer menu") != std::string::npos);
  CHECK(subtitle.find("Ctrl+Shift+F9") != std::string::npos);
}

} // namespace dwe::ui
