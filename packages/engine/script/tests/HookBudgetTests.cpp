#include <ScriptVm.hpp>

#include <doctest/doctest.h>
#include <sol/sol.hpp>

#include <chrono>
#include <cstddef>
#include <string>

#include "script_test_support.hpp"

using namespace dwe;
using script::ApiCall;
using script::ApiValue;
using script::testing::checkCeilingStop;
using script::testing::environmentOf;
using script::testing::errorOf;
using script::testing::makeVm;
using script::testing::ShortDeadline;
using script::testing::SmallLimits;
using script::testing::TestDeadline;
using script::testing::UnreachableInstructions;

TEST_CASE("a hook's handlers share one budget, and a pack has a limited number of them") {
  auto vm = makeVm(SmallLimits);
  REQUIRE(vm->hooks().declare("story.day_passed"));
  auto mod = environmentOf(*vm, "my_mod");
  REQUIRE(mod.run(
      "for _ = 1, 64 do hooks.on('story.day_passed', function() for i = 1, 300000 do end end) end",
      "=my_mod"));
  CHECK(errorOf(mod.run("hooks.on('story.day_passed', function() end)", "=my_mod")) ==
        "my_mod:1: a pack cannot register more handlers of the event story.day_passed");
  const auto report = vm->hooks().fire("story.day_passed");
  REQUIRE(report.has_value());
  // A million instructions pay for three of the loops, not for all 64: the one that spends the rest
  // fails, and the others are skipped.
  CHECK(report->handlersRun + report->handlersSkipped == 64);
  CHECK(report->handlersFailed == 1);
  CHECK(report->handlersSkipped > 55);
}

TEST_CASE(
    "a module calling into Lua through a ScriptCall shares the budget with the hooks it fires") {
  auto vm = makeVm(SmallLimits);
  REQUIRE(vm->hooks().declare("ui.clicked"));
  script::HookRegistry hooks = vm->hooks();
  REQUIRE(
      vm->api().publish("ui", "click", [hooks](const ApiCall&) mutable -> core::Result<ApiValue> {
        auto report = hooks.fire("ui.clicked");
        if (!report) {
          return std::unexpected{report.error()};
        }
        return ApiValue{};
      }));
  auto mod = environmentOf(*vm, "my_mod");
  REQUIRE(mod.run("hooks.on('ui.clicked', function() for i = 1, 300000 do end end)", "=my_mod"));
  REQUIRE(vm->runString("function spin() while true do ui.click() end end", "test"));
  const script::ScriptCall call{*vm};
  sol::protected_function spin = call.lua()["spin"];
  const sol::protected_function_result result = spin();
  REQUIRE_FALSE(result.valid());
  CHECK(sol::stack::get<std::string>(call.lua().lua_state(), result.stack_index())
            .contains("ran too long"));
}

namespace {

// What the hooks that ui.click fired did, added up.
struct ClickTotals {
  std::size_t failed = 0;
  std::size_t skipped = 0;
};

// Declares ui.clicked and publishes ui.click(), which fires it from inside the script's call;
// my_mod handles it with a loop that never ends.
void publishEndlessClick(script::ScriptVm& vm, ClickTotals& totals) {
  REQUIRE(vm.hooks().declare("ui.clicked"));
  script::HookRegistry hooks = vm.hooks();
  REQUIRE(vm.api().publish("ui", "click",
                           [hooks, &totals](const ApiCall&) mutable -> core::Result<ApiValue> {
                             auto report = hooks.fire("ui.clicked");
                             if (!report) {
                               return std::unexpected{report.error()};
                             }
                             totals.failed += report->handlersFailed;
                             totals.skipped += report->handlersSkipped;
                             return ApiValue{};
                           }));
  auto mod = environmentOf(vm, "my_mod");
  REQUIRE(mod.run("hooks.on('ui.clicked', function() while true do end end)", "=my_mod"));
}

} // namespace

TEST_CASE(
    "a hook fired inside a call gets its own smaller budget, and the call pays for what it spent") {
  SUBCASE("instructions") {
    // Each click's handler loops until its 100000 instructions run out; the call's 250000 pay for
    // two clicks.
    constexpr script::ScriptLimits Limits{.instructionsPerCall = 250'000,
                                          .callDeadline = TestDeadline,
                                          .instructionsPerHook = 100'000,
                                          .hookDeadline = TestDeadline,
                                          .hookInstructionsPerFrame = UnreachableInstructions,
                                          .hookTimePerFrame = TestDeadline};
    ClickTotals totals;
    auto vm = makeVm(Limits);
    publishEndlessClick(*vm, totals);
    REQUIRE(vm->runString(
        "clicks = 0 function go(count) for _ = 1, count do ui.click() clicks = clicks + 1 end end",
        "test"));
    REQUIRE(vm->runString("clicks = 0 go(2)", "test"));
    CHECK(script::ScriptCall{*vm}.lua()["clicks"].get<int>() == 2);
    CHECK(totals.failed == 2);
    CHECK(errorOf(vm->runString("clicks = 0 go(3)", "test")).contains("ran too long"));
    CHECK(script::ScriptCall{*vm}.lua()["clicks"].get<int>() < 3);
  }
  SUBCASE("the hook's deadline, when it is the earlier one") {
    // The handler stops after its 50 ms; the call, with a minute, goes on.
    constexpr script::ScriptLimits Limits{.instructionsPerCall = UnreachableInstructions,
                                          .callDeadline = TestDeadline,
                                          .instructionsPerHook = UnreachableInstructions,
                                          .hookDeadline = std::chrono::milliseconds{50},
                                          .hookInstructionsPerFrame = UnreachableInstructions,
                                          .hookTimePerFrame = TestDeadline};
    ClickTotals totals;
    auto vm = makeVm(Limits);
    publishEndlessClick(*vm, totals);
    CHECK(vm->runString("ui.click() after = true", "test"));
    CHECK(totals.failed == 1);
    CHECK(script::ScriptCall{*vm}.lua()["after"].get<bool>());
  }
  SUBCASE("the call's deadline, when it is the earlier one") {
    // The hook could run for a minute, but the call has 200 ms: both stop then.
    ClickTotals totals;
    auto vm = makeVm({.instructionsPerCall = UnreachableInstructions,
                      .callDeadline = ShortDeadline.callDeadline,
                      .instructionsPerHook = UnreachableInstructions,
                      .hookDeadline = TestDeadline,
                      .hookInstructionsPerFrame = UnreachableInstructions,
                      .hookTimePerFrame = TestDeadline});
    publishEndlessClick(*vm, totals);
    checkCeilingStop(*vm, "ui.click() while true do end");
    CHECK(totals.failed == 1);
  }
}

TEST_CASE("nested hooks pay their pack's frame budget, which nothing credits back") {
  // A fire may spend 100000 instructions and the frame 150000: the second click gets the 50000
  // left, the third none.
  constexpr script::ScriptLimits Limits{.instructionsPerCall = 10'000'000,
                                        .callDeadline = TestDeadline,
                                        .instructionsPerHook = 100'000,
                                        .hookDeadline = TestDeadline,
                                        .hookInstructionsPerFrame = 150'000,
                                        .hookTimePerFrame = TestDeadline};
  ClickTotals totals;
  auto vm = makeVm(Limits);
  publishEndlessClick(*vm, totals);
  REQUIRE(vm->runString("for _ = 1, 3 do ui.click() end", "test"));
  CHECK(totals.failed == 2);
  CHECK(totals.skipped == 1);
  vm->hooks().beginFrame();
  REQUIRE(vm->runString("ui.click()", "test"));
  CHECK(totals.failed == 3);
}

TEST_CASE(
    "a hook that runs out inside a coroutine leaves the main thread's budget checks as they were") {
  constexpr script::ScriptLimits Limits{.instructionsPerCall = 1'000'000,
                                        .callDeadline = TestDeadline,
                                        .instructionsPerHook = 100'000,
                                        .hookDeadline = TestDeadline,
                                        .hookInstructionsPerFrame = UnreachableInstructions,
                                        .hookTimePerFrame = TestDeadline};
  ClickTotals totals;
  auto vm = makeVm(Limits);
  publishEndlessClick(*vm, totals);
  // Were the main thread's hook left on every instruction, each would cost a thousand and this loop
  // would stop.
  CHECK(vm->runString("local click = coroutine.wrap(function() ui.click() end) click()"
                      " local n = 0 for _ = 1, 100000 do n = n + 1 end",
                      "test"));
  CHECK(totals.failed == 1);
}
