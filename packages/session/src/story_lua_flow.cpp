#include <ApiRegistry.hpp>
#include <CoreLog.hpp>
#include <ScriptVm.hpp>
#include <SessionStoryFlow.hpp>
#include <SessionStoryLua.hpp>
#include <StoryLuaCalls.hpp>
#include <StoryRunner.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::session {

namespace {

using game::story::StoryOrders;
using game::story::StoryRunner;
using script::ApiCall;
using script::ApiValue;

constexpr std::string_view NoRunner = "the story runner is not built yet";

// A map operand: the original's number, or a map's id (`twna01`, `<pack>:<name>`), which may name
// a map a pack adds.
core::Result<std::int64_t> mapOperand(const ApiCall& call, StoryModules& modules) {
  const auto id = call.text(0);
  if (!id) {
    return call.integer(0);
  }
  const std::optional<std::int32_t> number = modules.mapNumber(*id);
  if (!number) {
    return core::fail(std::format("no map '{}' in data/maps", *id));
  }
  return *number;
}

} // namespace

void StoryMapChanges::startMapChange(std::int32_t map, std::int32_t exit, bool showName) {
  core::logDebug("[port:story] scriptTickChangeMap (map.c:5277): map {} exit {} name {}", map, exit,
                 showName);
  if (!target_) {
    core::logError("[port:story] the map change to map {} exit {} is not played: the player stays",
                   map, exit);
    unplayed_ = true;
    return;
  }
  if (!target_(map, exit, showName)) {
    // The target says why: no such map is an error, a map the story lock keeps closed is not.
    core::logDebug("[port:story] the map change to map {} exit {} is not played: the player stays",
                   map, exit);
    unplayed_ = true;
  }
}

void StoryFieldControl::setTarget(StoryHoldTarget target) {
  target_ = std::move(target);
  apply();
}

void StoryFieldControl::freeze() {
  held_ = true;
  apply();
}

void StoryFieldControl::release() {
  held_ = false;
  apply();
}

void StoryFieldControl::apply() {
  core::logDebug("[port:story] scriptPauseGame (script_interp.c:2727): player held {}", held_);
  if (target_) {
    target_(held_);
  }
}

core::Result<void> StoryLuaHost::publishFlowApi(StoryOrders& orders,
                                                const std::function<StoryRunner*()>& runner) {
  script::ApiRegistry api = vm_->api();
  std::vector<core::Result<void>> published;
  // script_interp.c: scriptInstructionFBtoFF (set_script) and scriptInstruction64to7E
  // (section_on_exit) change the runner's script flow.
  published.push_back(api.publish(StoryNamespace, story_api::SetScript,
                                  [runner](const ApiCall& call) -> core::Result<ApiValue> {
                                    const auto operands = integers<2>(call);
                                    if (!operands) {
                                      return std::unexpected{operands.error()};
                                    }
                                    StoryRunner* flow = runner();
                                    if (flow == nullptr) {
                                      return core::fail(std::string{NoRunner});
                                    }
                                    return nothingFrom(
                                        flow->setScript((*operands)[0], (*operands)[1]));
                                  }));
  published.push_back(api.publish(StoryNamespace, story_api::SectionOnExit,
                                  [runner](const ApiCall& call) -> core::Result<ApiValue> {
                                    const auto section = call.integer(0);
                                    if (!section) {
                                      return std::unexpected{section.error()};
                                    }
                                    StoryRunner* flow = runner();
                                    if (flow == nullptr) {
                                      return core::fail(std::string{NoRunner});
                                    }
                                    return nothingFrom(flow->sectionOnExit(*section));
                                  }));
  // script_interp.c: scriptInstruction46to58: warp_to and teleport end the section with a map
  // change (MapChangeWait).
  const auto warpTo = [this](const ApiCall& call) -> core::Result<ApiValue> {
    const auto map = mapOperand(call, modules_);
    if (!map) {
      return std::unexpected{map.error()};
    }
    const auto exit = call.integer(1);
    if (!exit) {
      return std::unexpected{exit.error()};
    }
    const auto arrival = call.integer(2);
    if (!arrival) {
      return std::unexpected{arrival.error()};
    }
    auto change = StoryOrders::warpTo(*map, *exit, *arrival);
    if (!change) {
      return std::unexpected{change.error()};
    }
    yield_.wait = *change;
    return ApiValue{};
  };
  published.push_back(api.publishWaiting(StoryNamespace, story_api::WarpTo, warpTo));
  published.push_back(api.publishWaiting(StoryNamespace, story_api::WarpToWide, warpTo));
  published.push_back(
      api.publishWaiting(StoryNamespace, story_api::Teleport,
                         [this, &orders](const ApiCall& call) -> core::Result<ApiValue> {
                           const auto variable = call.integer(0);
                           if (!variable) {
                             return std::unexpected{variable.error()};
                           }
                           auto change = orders.teleport(*variable);
                           if (!change) {
                             return std::unexpected{change.error()};
                           }
                           yield_.wait = *change;
                           return ApiValue{};
                         }));
  published.push_back(api.publish(
      StoryNamespace, story_api::MapNumber, [this](const ApiCall& call) -> core::Result<ApiValue> {
        const auto id = call.text(0);
        if (!id) {
          return std::unexpected{id.error()};
        }
        return mapOperand(call, modules_).transform([](std::int64_t number) {
          return ApiValue{number};
        });
      }));
  return firstFailure(published);
}

} // namespace dwe::session
