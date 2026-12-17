#pragma once

#include <string_view>

// The fields of the list entries more than one view publishes.
namespace dwe::screens {

inline constexpr std::string_view NameField = "name";
inline constexpr std::string_view LabelField = "label";
inline constexpr std::string_view IconField = "icon";
inline constexpr std::string_view IconRectField = "icon_rect";
inline constexpr std::string_view ValueField = "value";
inline constexpr std::string_view MinField = "min";
inline constexpr std::string_view MaxField = "max";
inline constexpr std::string_view TwoToneField = "two_tone";
inline constexpr std::string_view NeedField = "need";

} // namespace dwe::screens
