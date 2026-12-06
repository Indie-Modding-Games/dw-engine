#pragma once

#include <FlingTuning.hpp>

#include <limits>

namespace dwe::app::touch {

// dragThreshold is the caller's (ImGuiTouchScroll::dragWindow).
inline constexpr input::touch::FlingTuning ImGuiFlingTuning{
    .dragThreshold = 0.0F,
    .anchor = input::touch::DragAnchor::Press,
    .speedWindow = input::touch::SpeedWindow::SinceLastMove,
    .minSampleSeconds = 1.0F / 240.0F,
    .keptSpeed = 0.4F,
    .maxDragSpeed = 7000.0F,
    .maxRestSeconds = std::numeric_limits<float>::infinity(),
    .minFlingSpeed = 30.0F,
    .maxFlingSpeed = 7000.0F,
    .decayPerSecond = 3.5F,
    .stopSpeed = 30.0F,
    .stopAtEdge = true,
};

} // namespace dwe::app::touch
