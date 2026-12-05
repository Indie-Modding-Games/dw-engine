#include <ApiRegistry.hpp>
#include <CoreAssert.hpp>
#include <CoreLog.hpp>
#include <ScriptVm.hpp>
#include <SessionMessages.hpp>
#include <SessionStoryLua.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace dwe::session {
namespace {

using game::story::FileJump;
using game::story::SectionEnded;
using game::story::SectionFailed;
using game::story::SectionRef;
using game::story::SectionReturned;
using game::story::SectionStep;
using game::story::StoryOrders;
using script::ApiCall;
using script::ApiValue;

using OneOperandOrder = core::Result<void> (StoryOrders::*)(std::int64_t);
using TwoOperandOrder = core::Result<void> (StoryOrders::*)(std::int64_t, std::int64_t);

struct NamedOrder1 {
  std::string_view name;
  OneOperandOrder run;
};

struct NamedOrder2 {
  std::string_view name;
  TwoOperandOrder run;
};

constexpr std::array OneOperandOrders{
    NamedOrder1{.name = story_api::SetTrigger, .run = &StoryOrders::setTrigger},
    NamedOrder1{.name = story_api::UnsetTrigger, .run = &StoryOrders::unsetTrigger},
};

constexpr std::array TwoOperandOrders{
    NamedOrder2{.name = story_api::SetVariable, .run = &StoryOrders::setVariable},
    NamedOrder2{.name = story_api::AddToVariable, .run = &StoryOrders::addToVariable},
    NamedOrder2{.name = story_api::ReduceVariable, .run = &StoryOrders::reduceVariable},
    NamedOrder2{.name = story_api::CopyVariable, .run = &StoryOrders::copyVariable},
    NamedOrder2{.name = story_api::StoreRandom, .run = &StoryOrders::storeRandom},
};

core::Result<ApiValue> nothing(const core::Result<void>& done) {
  if (!done) {
    return std::unexpected{done.error()};
  }
  return ApiValue{};
}

core::Result<SectionRef> sectionRef(std::int64_t script, std::int64_t section) {
  constexpr std::int64_t Highest = std::numeric_limits<std::uint16_t>::max();
  if (script < 0 || script > Highest || section < 0 || section > Highest) {
    return core::fail(messages::formatMessage(messages::NoStorySection, script, section));
  }
  return SectionRef{.script = static_cast<std::uint16_t>(script),
                    .section = static_cast<std::uint16_t>(section)};
}

using Published = std::vector<core::Result<void>>;

// A read of the state by number: the trigger's or the variable's value.
template <class Read>
auto stateRead(Read read) {
  return [read](const ApiCall& call) -> core::Result<ApiValue> {
    const auto index = call.integer(0);
    if (!index) {
      return std::unexpected{index.error()};
    }
    const auto value = read(*index);
    if (!value) {
      return std::unexpected{value.error()};
    }
    return ApiValue{*value};
  };
}

void publishStateReads(script::ApiRegistry& api, Published& published,
                       game::story::StoryStatePort& state) {
  published.push_back(
      api.publish(StoryNamespace, story_api::Trigger,
                  stateRead([&state](std::int64_t trigger) { return state.trigger(trigger); })));
  published.push_back(
      api.publish(StoryNamespace, story_api::Variable,
                  stateRead([&state](std::int64_t variable) { return state.variable(variable); })));
}

void publishOrders(script::ApiRegistry& api, Published& published, StoryOrders& orders) {
  for (const NamedOrder1& order : OneOperandOrders) {
    published.push_back(
        api.publish(StoryNamespace, order.name,
                    [&orders, run = order.run](const ApiCall& call) -> core::Result<ApiValue> {
                      const auto operand = call.integer(0);
                      if (!operand) {
                        return std::unexpected{operand.error()};
                      }
                      return nothing((orders.*run)(*operand));
                    }));
  }
  for (const NamedOrder2& order : TwoOperandOrders) {
    published.push_back(
        api.publish(StoryNamespace, order.name,
                    [&orders, run = order.run](const ApiCall& call) -> core::Result<ApiValue> {
                      const auto first = call.integer(0);
                      if (!first) {
                        return std::unexpected{first.error()};
                      }
                      const auto second = call.integer(1);
                      if (!second) {
                        return std::unexpected{second.error()};
                      }
                      return nothing((orders.*run)(*first, *second));
                    }));
  }
}

void publishWaits(script::ApiRegistry& api, Published& published,
                  std::optional<game::story::Wait>& wait) {
  published.push_back(api.publishWaiting(StoryNamespace, story_api::Delay,
                                         [&wait](const ApiCall& call) -> core::Result<ApiValue> {
                                           const auto frames = call.integer(0);
                                           if (!frames) {
                                             return std::unexpected{frames.error()};
                                           }
                                           wait = StoryOrders::delay(*frames);
                                           return ApiValue{};
                                         }));
  published.push_back(api.publishWaiting(StoryNamespace, story_api::JumpToFile,
                                         [&wait](const ApiCall& call) -> core::Result<ApiValue> {
                                           const auto script = call.integer(0);
                                           if (!script) {
                                             return std::unexpected{script.error()};
                                           }
                                           const auto section = call.integer(1);
                                           if (!section) {
                                             return std::unexpected{section.error()};
                                           }
                                           const auto target = sectionRef(*script, *section);
                                           if (!target) {
                                             return std::unexpected{target.error()};
                                           }
                                           wait = FileJump{.target = *target, .linkDepth = 0};
                                           return ApiValue{};
                                         }));
}

// story.play_sound(slot, sound), op 0x5A: as script_interp.c: scriptInstruction5Ato5F, it hands
// both operands to the sound slots (sound.c: playSound) and goes on; a sound that cannot play
// stays silent.
auto playSound(game::story::SoundPort& sound) {
  return [&sound](const ApiCall& call) -> core::Result<ApiValue> {
    const auto slot = call.integer(0);
    if (!slot) {
      return std::unexpected{slot.error()};
    }
    const auto value = call.integer(1);
    if (!value) {
      return std::unexpected{value.error()};
    }
    core::logDebug(
        "[port:audio] scriptInstruction5Ato5F (script_interp.c:1550): play_sound({}, {})", *slot,
        *value);
    sound.playSound(*slot, *value);
    return ApiValue{};
  };
}

} // namespace

StoryLuaHost::StoryLuaHost(script::ScriptVm& vm, const assets::VirtualFileSystem& files)
    : vm_{&vm}, modules_{vm, files} {}

core::Result<void> StoryLuaHost::publishApi(game::story::StoryStatePort& state,
                                            game::story::StoryOrders& orders,
                                            game::story::SoundPort& sound) {
  script::ApiRegistry api = vm_->api();
  Published published;
  published.push_back(api.publishValue(StoryNamespace, story_api::Ended, ApiValue{true}));
  publishStateReads(api, published, state);
  publishOrders(api, published, orders);
  publishWaits(api, published, yield_.wait);
  published.push_back(api.publish(StoryNamespace, story_api::PlaySound, playSound(sound)));
  const auto failed = std::ranges::find_if(published, [](const auto& result) { return !result; });
  return failed == published.end() ? core::Result<void>{} : *failed;
}

core::Result<void> StoryLuaHost::reloadScripts() {
  if (!sections_.empty()) {
    return core::fail("a story section is running");
  }
  modules_.clear();
  return {};
}

core::Result<game::story::SectionHandle> StoryLuaHost::start(SectionRef section) {
  auto coroutine = modules_.open(section, nextHandle_);
  if (!coroutine) {
    return std::unexpected{coroutine.error()};
  }
  const game::story::SectionHandle handle = nextHandle_++;
  sections_.emplace(handle, std::move(*coroutine));
  return handle;
}

std::vector<std::int32_t> StoryLuaHost::lines(game::story::SectionHandle handle) const {
  const auto found = sections_.find(handle);
  return found == sections_.end() ? std::vector<std::int32_t>{} : found->second.lines();
}

std::optional<SectionStep> StoryLuaHost::driveTask(game::story::SectionHandle handle,
                                                   game::story::ResumeValue& value) {
  const auto waiting = tasks_.find(handle);
  if (waiting == tasks_.end()) {
    return std::nullopt;
  }
  const game::story::TaskStep step = waiting->second.task->tick();
  if (std::holds_alternative<game::story::TaskRunning>(step)) {
    return game::story::Wait{game::story::FrameWait{.frames = 1, .result = {}}};
  }
  const std::uint32_t linkDepth = waiting->second.linkDepth;
  tasks_.erase(waiting);
  if (const auto* done = std::get_if<game::story::TaskDone>(&step)) {
    value = done->value;
    return std::nullopt;
  }
  if (const auto* jump = std::get_if<game::story::TaskJump>(&step)) {
    return game::story::Wait{FileJump{.target = jump->target, .linkDepth = linkDepth}};
  }
  if (std::holds_alternative<game::story::TaskEnded>(step)) {
    return game::story::SectionEnded{};
  }
  return game::story::Wait{std::get<game::story::TaskMapChange>(step).change};
}

SectionStep StoryLuaHost::resume(game::story::SectionHandle handle,
                                 game::story::ResumeValue value) {
  const auto found = sections_.find(handle);
  DWE_ASSERT(found != sections_.end());
  // A task that ends in the frame it starts lets the section go on and wait again; a section that
  // only ever does that would never give the frame back.
  constexpr int MostTasksInAFrame = 256;
  for (int round = 0; round < MostTasksInAFrame; ++round) {
    if (auto step = driveTask(handle, value)) {
      return *step;
    }
    yield_.wait.reset();
    yield_.task.reset();
    const ApiValue resumed = value ? ApiValue{*value} : ApiValue{};
    const script::CoroutineStep step = found->second.resume(resumed);
    if (const auto* waiting = std::get_if<script::CoroutineWaiting>(&step)) {
      if (yield_.task) {
        tasks_.insert_or_assign(handle, WaitingTask{.task = std::exchange(yield_.task, nullptr),
                                                    .linkDepth = waiting->callDepth});
        value.reset();
        continue;
      }
      if (!yield_.wait) {
        return SectionFailed{.message = std::string{messages::WaitWithoutStoryWait}};
      }
      game::story::Wait wait = *std::exchange(yield_.wait, std::nullopt);
      if (auto* jump = std::get_if<FileJump>(&wait)) {
        jump->linkDepth = waiting->callDepth;
      }
      return wait;
    }
    if (const auto* finished = std::get_if<script::CoroutineFinished>(&step)) {
      if (finished->value == ApiValue{true}) {
        return SectionEnded{};
      }
      if (std::holds_alternative<std::monostate>(finished->value)) {
        return SectionReturned{};
      }
      return SectionFailed{.message = std::string{messages::BadSectionReturn}};
    }
    return SectionFailed{.message = std::get<script::CoroutineFailed>(step).message};
  }
  return SectionFailed{.message = std::string{messages::TooManyStoryTasks}};
}

void StoryLuaHost::close(game::story::SectionHandle handle) {
  tasks_.erase(handle);
  sections_.erase(handle);
  modules_.closed(handle);
}

} // namespace dwe::session
