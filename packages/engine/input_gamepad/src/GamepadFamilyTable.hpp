#pragma once

#include <ButtonSymbol.hpp>
#include <FaceStyle.hpp>
#include <FamilyInfo.hpp>
#include <GamepadSymbols.hpp>
#include <PlatformEvents.hpp>

#include <array>

namespace dwe::input::gamepad {

inline constexpr char StickClickLetter = 'S';
inline constexpr char StickClickNumber = '3';

inline constexpr std::array GenericSymbols{
    ButtonSymbol{.button = platform::GamepadButton::Start, .symbol = "START"},
    ButtonSymbol{.button = platform::GamepadButton::Back, .symbol = "SELECT"},
};
inline constexpr std::array XboxSymbols{
    ButtonSymbol{.button = platform::GamepadButton::Start, .symbol = symbols::Menu},
    ButtonSymbol{.button = platform::GamepadButton::Back, .symbol = symbols::View},
};
inline constexpr std::array PlayStationSymbols{
    ButtonSymbol{.button = platform::GamepadButton::Start, .symbol = "OPTIONS"},
    ButtonSymbol{.button = platform::GamepadButton::Back, .symbol = "CREATE"},
};
inline constexpr std::array NintendoSymbols{
    ButtonSymbol{.button = platform::GamepadButton::Start, .symbol = "+"},
    ButtonSymbol{.button = platform::GamepadButton::Back, .symbol = "-"},
};
inline constexpr std::array TouchSymbols{
    ButtonSymbol{.button = platform::GamepadButton::South, .symbol = symbols::Accept},
    ButtonSymbol{.button = platform::GamepadButton::East, .symbol = symbols::Back},
};

// One row per GamepadFamily, in its order; Generic, the first, is the fallback.
inline constexpr std::array FamilyTable{
    FamilyInfo{.family = platform::GamepadFamily::Generic,
               .id = "generic",
               .label = "Generic",
               .faceStyle = FaceStyle::Positions,
               .stickClickMark = StickClickLetter,
               .leftTrigger = "LT",
               .rightTrigger = "RT",
               .usedOnConnect = false,
               .buttonSymbols = GenericSymbols},
    FamilyInfo{.family = platform::GamepadFamily::Xbox,
               .id = "xbox",
               .label = "Xbox",
               .faceStyle = FaceStyle::Letters,
               .stickClickMark = StickClickLetter,
               .leftTrigger = "LT",
               .rightTrigger = "RT",
               .usedOnConnect = false,
               .buttonSymbols = XboxSymbols},
    FamilyInfo{.family = platform::GamepadFamily::PlayStation,
               .id = "playstation",
               .label = "PlayStation",
               .faceStyle = FaceStyle::Shapes,
               .stickClickMark = StickClickNumber,
               .leftTrigger = "L2",
               .rightTrigger = "R2",
               .usedOnConnect = false,
               .buttonSymbols = PlayStationSymbols},
    FamilyInfo{.family = platform::GamepadFamily::Nintendo,
               .id = "nintendo",
               .label = "Nintendo",
               .faceStyle = FaceStyle::Letters,
               .stickClickMark = StickClickLetter,
               .leftTrigger = "ZL",
               .rightTrigger = "ZR",
               .usedOnConnect = false,
               .buttonSymbols = NintendoSymbols},
    FamilyInfo{.family = platform::GamepadFamily::Steam,
               .id = "steam",
               .label = "Steam",
               .faceStyle = FaceStyle::Letters,
               .stickClickMark = StickClickLetter,
               .leftTrigger = "LT",
               .rightTrigger = "RT",
               .usedOnConnect = false,
               .buttonSymbols = XboxSymbols},
    FamilyInfo{.family = platform::GamepadFamily::Touch,
               .id = "touch",
               .label = "Touch",
               .faceStyle = FaceStyle::Positions,
               .stickClickMark = StickClickLetter,
               .leftTrigger = "LT",
               .rightTrigger = "RT",
               .usedOnConnect = true,
               .buttonSymbols = TouchSymbols},
};

} // namespace dwe::input::gamepad
