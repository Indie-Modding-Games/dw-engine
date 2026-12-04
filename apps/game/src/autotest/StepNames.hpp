#pragma once

#include <optional>
#include <string_view>

#include "autotest/AutotestRoute.hpp"

namespace dwe::app {

// What an expect_change step asks of a setting against its remembered value.
inline constexpr std::string_view ChangedUp = "up";
inline constexpr std::string_view ChangedDown = "down";
inline constexpr std::string_view ChangedAtAll = "changed";

// What an expect_text_fits step names to check every shown document.
inline constexpr std::string_view AllDocuments = "all";

[[nodiscard]] std::optional<AutotestStep::Kind> autotestStepKind(std::string_view name);

} // namespace dwe::app
