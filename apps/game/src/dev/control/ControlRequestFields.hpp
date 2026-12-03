#pragma once

#include <dwe/core/error.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "ControlRequest.hpp"

namespace dwe::app {

// An hour of ticks: a longer advance or press is a mistake of the caller.
inline constexpr std::uint64_t MaxControlTicks = 60ULL * 60 * 60;

// The fields of a request's JSON object, checked as the commands read them.
[[nodiscard]] core::Result<std::string> textField(const JsonValue& request, std::string_view key);
[[nodiscard]] core::Result<std::uint64_t> ticksField(const JsonValue& request,
                                                     std::uint64_t fallback);
[[nodiscard]] core::Result<std::optional<std::int32_t>> exitField(const JsonValue& request);
[[nodiscard]] core::Result<std::uint64_t> wholeField(const JsonValue& value, std::string_view key,
                                                     double last);
[[nodiscard]] core::Result<StoryRun> storyRunField(const JsonValue& request);
[[nodiscard]] core::Result<StoryWrite> storyWriteField(const JsonValue& request);
core::Result<void> readKeys(const JsonValue& request, ControlRequest& out, bool required);
// A text a script call takes between quotes: the place and battle arguments never need quotes,
// backslashes or line breaks, so none is let through.
[[nodiscard]] core::Result<std::string> scriptArgument(std::string_view text);

} // namespace dwe::app
