// The need bubble's style (need_bubble_style; ui/hud/need_bubble.rcss).

#include <doctest/doctest.h>

#include <optional>
#include <string>

#include "core/settings/NeedBubbleOptions.hpp"
#include "core/settings/UserSettings.hpp"

namespace dwe::app {
namespace {

TEST_CASE("the need bubble's styles read back by name and an unknown one is balloon_chips") {
  CHECK(needBubbleStyleName(std::string{"classic"}) == "classic");
  CHECK(needBubbleStyleName(std::string{"tidy_pill"}) == "tidy_pill");
  CHECK(needBubbleStyleName(std::string{"balloon_chips"}) == "balloon_chips");
  CHECK(needBubbleStyleName(std::string{"thought_cloud"}) == "thought_cloud");
  CHECK(needBubbleStyleName(std::string{"bubbles"}) == DefaultNeedBubbleStyle);
  CHECK(needBubbleStyleName(std::nullopt) == "balloon_chips");
}

TEST_CASE(
    "settings saved before the need bubble's style show balloon_chips, a chosen one round trips") {
  const auto old = parseUserSettings("need_bubble_stack: true\n");
  REQUIRE(old.has_value());
  CHECK_FALSE(old->ui.needBubbleStyle.has_value());
  CHECK(needBubbleStyleName(old->ui.needBubbleStyle) == "balloon_chips");
  UserSettings chosen;
  chosen.ui.needBubbleStyle = "thought_cloud";
  const auto text = formatUserSettings(chosen);
  REQUIRE(text.has_value());
  const auto read = parseUserSettings(*text);
  REQUIRE(read.has_value());
  CHECK(needBubbleStyleName(read->ui.needBubbleStyle) == "thought_cloud");
}

} // namespace
} // namespace dwe::app
