#pragma once

#include <dwe/core/math.hpp>

#include <string>
#include <string_view>

#include "autotest/AutotestHost.hpp"
#include "autotest/AutotestRoute.hpp"

namespace dwe::app {

// The value of a setting as a route reads it: has_class.*, saves.files, field.overlaps,
// field.npc.<id>, story.trigger.<n> and story.var.<n>, the partner's live status for partner.*
// settings, and the UI's published ones otherwise.
[[nodiscard]] std::string autotestSetting(const AutotestHost& host, std::string_view name);

// What of the condition does not hold now, or empty if all of it does.
[[nodiscard]] std::string unmetCondition(const AutotestHost& host, const AutotestCondition& until);

// Whether `now` moved from `before` as an expect_change step asks: up, down or changed at all.
[[nodiscard]] bool movedAsAsked(std::string_view before, std::string_view now,
                                std::string_view asked);

// Whether a setting's text is a number in the range, ends included.
[[nodiscard]] bool inRange(std::string_view text, AutotestRange range);

// Where the player is, for a failure's message.
[[nodiscard]] std::string whereThePlayerIs(const FieldFeature* scene);

[[nodiscard]] float groundDistance(glm::vec3 a, glm::vec3 b);

} // namespace dwe::app
