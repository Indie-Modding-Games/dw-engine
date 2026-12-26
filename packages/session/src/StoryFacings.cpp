#include <ApiRegistry.hpp>
#include <CoreLog.hpp>
#include <ScriptCoroutine.hpp>
#include <SessionMessages.hpp>
#include <SessionStoryLua.hpp>
#include <StoryAdapter.hpp>
#include <StoryFacings.hpp>
#include <StoryPatches.hpp>
#include <StoryState.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace dwe::session {

namespace {

// The degrees the packs' patches say `name` faces, or nothing: no patch does, or it has nowhere to
// look now.
core::Result<std::optional<double>> facingFrom(StoryPatches& patches, std::string_view name) {
  const script::ScriptModule* patch = patches.findFacing(name);
  if (patch == nullptr) {
    return std::nullopt;
  }
  const std::array<script::ApiValue, 2> path{script::ApiValue{std::string{StoryPatchFaces}},
                                             script::ApiValue{std::string{name}}};
  auto function = patch->coroutine(path);
  if (!function) {
    return std::unexpected{function.error()};
  }
  const script::CoroutineStep step = function->resume();
  if (const auto* failed = std::get_if<script::CoroutineFailed>(&step)) {
    return core::fail(failed->message);
  }
  const auto* finished = std::get_if<script::CoroutineFinished>(&step);
  if (finished == nullptr) {
    return core::fail("it waited: only a section may");
  }
  if (std::holds_alternative<std::monostate>(finished->value)) {
    return std::nullopt;
  }
  if (const auto* whole = std::get_if<std::int64_t>(&finished->value)) {
    return static_cast<double>(*whole);
  }
  if (const auto* number = std::get_if<double>(&finished->value)) {
    return *number;
  }
  return core::fail("it gives degrees, or nil");
}

} // namespace

std::optional<double> StoryFacings::at(StoryLuaHost& host, const game::story::StoryState& state,
                                       std::string_view name, std::int64_t minute) {
  const std::size_t triggers = state.triggersSet();
  const auto known = answers_.find(name);
  if (known != answers_.end() && known->second.minute == minute &&
      known->second.triggers == triggers) {
    return known->second.degrees;
  }
  Answer& answer =
      known != answers_.end() ? known->second : answers_.emplace(name, Answer{}).first->second;
  answer.minute = minute;
  answer.triggers = triggers;
  const auto facing = facingFrom(host.modules().patches(), name);
  if (!facing && !answer.failed) {
    core::logError(
        "{}", messages::formatMessage(messages::StoryFacingFailed, name, facing.error().message));
  }
  answer.failed = !facing;
  answer.degrees = facing.value_or(std::nullopt);
  return answer.degrees;
}

std::optional<double> facingOf(StoryAdapter& story, std::string_view name, std::int64_t minute) {
  StoryLuaHost* host = story.host();
  return host != nullptr ? story.facings().at(*host, story.state(), name, minute) : std::nullopt;
}

} // namespace dwe::session
