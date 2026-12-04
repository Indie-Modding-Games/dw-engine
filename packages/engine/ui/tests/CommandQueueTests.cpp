#include <dwe/ui/ui.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <format>
#include <string>
#include <utility>
#include <variant>

#include "document/CommandQueue.hpp"

namespace dwe::ui {
namespace {

UiCommand named(std::string name, UiValue value = {}) {
  return UiCommand{.name = std::move(name), .value = std::move(value)};
}

TEST_CASE("the command queue keeps the commands in order up to its bound") {
  CommandQueue queue;
  for (std::size_t index = 0; index < CommandQueue::MaxPendingCommands; ++index) {
    REQUIRE(queue.send(named(std::format("command_{}", index))));
  }
  CHECK_FALSE(queue.send(named("one_too_many")));
  const auto commands = queue.takeCommands();
  REQUIRE(commands.size() == CommandQueue::MaxPendingCommands);
  CHECK(commands.front().name == "command_0");
  CHECK(commands.back().name == std::format("command_{}", CommandQueue::MaxPendingCommands - 1));
  CHECK(queue.takeCommands().empty());
  CHECK(queue.send(named("after_the_take")));
}

TEST_CASE("the command queue keeps the latest report of each name, up to its bound of names") {
  CommandQueue queue;
  CHECK(std::holds_alternative<std::monostate>(queue.reported("cursor")));
  REQUIRE(queue.report(named("cursor", 1.0)));
  REQUIRE(queue.report(named("cursor", 2.0)));
  CHECK(queue.reported("cursor") == UiValue{2.0});
  for (std::size_t index = 1; index < CommandQueue::MaxReportedNames; ++index) {
    REQUIRE(queue.report(named(std::format("name_{}", index), 0.0)));
  }
  CHECK_FALSE(queue.report(named("one_name_too_many", 0.0)));
  CHECK(queue.report(named("cursor", 3.0)));
  CHECK(queue.reported("cursor") == UiValue{3.0});
}

TEST_CASE("the command queue cues the sounds a script may name and no other") {
  CommandQueue queue;
  CHECK(queue.cueNamed("box_open"));
  CHECK(queue.cueNamed("box_close"));
  CHECK(queue.cueNamed("confirm"));
  CHECK_FALSE(queue.cueNamed("cancel"));
  queue.cue(UiCue::Move);
  const auto cues = queue.takeCues();
  REQUIRE(cues.size() == 4);
  CHECK(cues[0] == UiCue::BoxOpen);
  CHECK(cues[1] == UiCue::BoxClose);
  CHECK(cues[2] == UiCue::Confirm);
  CHECK(cues[3] == UiCue::Move);
  CHECK(queue.takeCues().empty());
}

} // namespace
} // namespace dwe::ui
