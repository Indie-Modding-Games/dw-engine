#pragma once

#include <FieldHudView.hpp>
#include <ScreenSettings.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::app {

// The farm bubble (an engine improvement; apps/docs/guides/quality-of-life.md): a still bubble
// with Meat over the meat farmer while a harvest waits. A UI setting and the command of the same
// name, saved with the user's settings (farm_bubble: true, false), on when not chosen yet.
inline constexpr std::string_view FarmBubbleSetting = "farm_bubble";
// What the HUD draws: hud.farm.{visible,x,y,icon,icon_rect}, and the revision that goes up when
// any of them changes.
inline constexpr std::string_view FarmBubbleList = "hud.farm";
inline constexpr std::string_view FarmBubbleRevisionSetting = "hud.farm.revision";

// The farmer's talk (script 207, section 11, which every layout of the city reaches through NPC
// slot 6): a harvest waits once a day has passed since the last Meat (variable 31, a day counter),
// or on the first talk, which gives Meat at once (none of triggers 74, 225 and 246 set yet).
inline constexpr std::size_t FarmerSlot = 6;
inline constexpr std::int32_t FarmDaysVariable = 31;
inline constexpr std::array<std::int32_t, 3> FarmFirstTalkTriggers{74, 225, 246};
// The Meat the farmer gives (give_item 38), whose icon the bubble carries.
inline constexpr std::int32_t FarmMeatItem = 38;
// The city's layouts with the farm: the first one and the twelve it grows into.
inline constexpr std::array<std::string_view, 13> FarmMaps{
    "twna01", "twna02", "twna03", "twna04", "twna05", "twna06", "twna07",
    "twna08", "twna09", "twna10", "twna11", "twna12", "twna13"};

struct FarmHarvest {
  std::int32_t daysSinceMeat = 0;
  // Whether any of FarmFirstTalkTriggers is set.
  bool talkedBefore = false;
};

[[nodiscard]] bool harvestWaits(const FarmHarvest& harvest);
[[nodiscard]] bool isFarmMap(std::string_view mapId);

struct FarmBubble {
  bool visible = false;
  // Where it hangs in the window, in percent from the top-left corner rounded to tenths.
  double x = 0.0;
  double y = 0.0;
  std::string icon;
  std::string iconRect;

  friend bool operator==(const FarmBubble&, const FarmBubble&) = default;
};

// The bubble: none while `shown` is false (the option off, the field stopped, another map) or the
// harvest is not ready, or when the farmer's point is off the window.
[[nodiscard]] FarmBubble farmBubbleOf(bool shown, const FarmHarvest& harvest,
                                      std::optional<screens::WindowFraction> farmer);

[[nodiscard]] screens::ScreenSettings settingsOf(const FarmBubble& bubble);

} // namespace dwe::app
