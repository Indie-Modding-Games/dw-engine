#pragma once

#include <optional>

namespace dwe::ui {

// The window the UI is designed at: 960 x 720, where one dp is one pixel (the original's 4:3
// picture fills that width). A window narrower than 4:3 (a phone held upright) would cut the menus
// at that width: below 4:3 the design widens, smoothly, up to 1280 dp at 1:1 and narrower, so the
// menus scale to the width and have more rows, which the backgrounds fill. 4:3 and wider keep
// the 960 x 720 design.
inline constexpr float DesignHeight = 720.0F;
inline constexpr float DesignWidth = 960.0F;
inline constexpr float NarrowestDesignWidth = 1280.0F;
inline constexpr float MinDpRatio = 0.5F;
inline constexpr float MaxDpRatio = 8.0F;

// On a monitor the menus do not grow all the way with the window: they take the highest half step
// at or below a pixel per dp each MonitorHeight pixels of height, never more than the design's fit.
inline constexpr float MonitorHeight = 960.0F;
inline constexpr float MonitorStep = 0.5F;

// Monitor: the half steps above. Design: the 960 x 720 design fills the window, as phones, tablets
// and the screens drawn for the whole window (the card table) need.
enum class UiFit { Monitor, Design };

// The pixels per dp of a window of this size at the player's scale option.
[[nodiscard]] float dpRatioFor(int width, int height, float scale, UiFit fit = UiFit::Design);

// The fit of the menus on the device this was built for.
[[nodiscard]] UiFit menuFit();

// The player's scale option within the range Ui::setScale documents, or nothing for a value that is
// not a number.
[[nodiscard]] std::optional<float> validScale(float scale);

} // namespace dwe::ui
