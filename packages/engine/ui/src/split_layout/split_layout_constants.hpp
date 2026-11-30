#pragma once

#include <array>
#include <string_view>

namespace dwe::ui {

// The documents' flags the skins and scripts read (base.rcss, screen_fit.lua).
inline constexpr std::string_view DsAttribute = "data-ds";
inline constexpr std::string_view FanAttribute = "data-fan";
inline constexpr std::string_view PanelAttribute = "data-panel";
inline constexpr std::string_view FlagOn = "1";

inline constexpr std::string_view TopProperty = "top";
inline constexpr std::string_view LeftProperty = "left";
inline constexpr std::string_view WidthProperty = "width";
inline constexpr std::string_view HeightProperty = "height";
inline constexpr std::array<std::string_view, 4> PlacedProperties{TopProperty, LeftProperty,
                                                                  WidthProperty, HeightProperty};
inline constexpr std::string_view PixelsFormat = "{}px";

} // namespace dwe::ui
