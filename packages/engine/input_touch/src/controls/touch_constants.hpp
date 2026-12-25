#pragma once

#include <CoreMath.hpp>

#include <cstdint>

namespace dwe::input::touch {

inline constexpr glm::vec4 PlainTint{1.0F, 1.0F, 1.0F, 1.0F};
inline constexpr glm::vec4 ConfirmTint{0.45F, 0.65F, 1.0F, 1.0F};
inline constexpr glm::vec4 CancelTint{1.0F, 0.45F, 0.45F, 1.0F};

// Sizes and distances in units: one unit is a button's side.
inline constexpr float UnitOfHeight = 0.12F;
inline constexpr float UnitOfWidth = 0.075F;
inline constexpr float PortraitUnit = 0.1F;
inline constexpr float ReachUnits = 0.15F;
inline constexpr float GapUnits = 0.35F;
inline constexpr float MarginUnits = 0.5F;
inline constexpr float BigUnits = 1.9F;
inline constexpr float RoundUnits = 1.2F;
inline constexpr float BubbleUnits = RoundUnits * 1.2F;
inline constexpr float FanItemUnits = RoundUnits * 0.87F;
inline constexpr float PillWidthUnits = 1.4F;
inline constexpr float PillHeightUnits = 1.04F;

inline constexpr float HubOfWidth = 0.91F;
inline constexpr float HubOfHeight = 0.7F;
inline constexpr float MenuRowLiftUnits = 0.3F;
inline constexpr float BackLeftOfHubUnits = (BigUnits * 0.5F) + GapUnits + (RoundUnits * 0.5F);
inline constexpr float SlotAboveHubUnits = (BigUnits * 0.5F) + GapUnits + (BubbleUnits * 0.5F);
inline constexpr float MenuActionStepUnits = RoundUnits + GapUnits;
inline constexpr float BagLeftOfHubUnits =
    BackLeftOfHubUnits + ((RoundUnits + BubbleUnits) * 0.5F) + GapUnits;
inline constexpr float PillFromMiddleUnits = (PillWidthUnits + GapUnits) * 0.5F;
inline constexpr float PillDownUnits = MarginUnits + (PillHeightUnits * 0.5F);

inline constexpr float FanFirstAngle = 112.0F;
inline constexpr float FanLastAngle = 207.0F;
inline constexpr float FanRadiusUnits = 4.1F;

inline constexpr float StickUnits = 1.5F;
inline constexpr float StickRestUnits = MarginUnits + 2.0F;
inline constexpr float StickDeadzone = 0.12F;
inline constexpr float WalkReach = 0.75F;
inline constexpr float StickFollowReach = 1.4F;
// A side's inset past this part of the window is a wrong one, and is cut to it.
inline constexpr float MaxInsetOfWindow = 0.25F;
inline constexpr float FieldStickZoneWidth = 0.5F;
inline constexpr float PanelStickZoneWidth = 0.3F;
inline constexpr float PanelStickZoneTop = 0.5F;

inline constexpr float RestingOpacity = 0.4F;
inline constexpr std::uint64_t IdleMs = 3000;
inline constexpr float FadeMs = 800.0F;
inline constexpr float GlowSpeed = 14.0F;
inline constexpr float MillisecondsPerSecond = 1000.0F;

} // namespace dwe::input::touch
