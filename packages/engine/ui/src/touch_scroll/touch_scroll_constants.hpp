#pragma once

#include <dwe/input/touch/scroll/fling_tuning.hpp>

#include <array>
#include <limits>
#include <string_view>

namespace dwe::ui {

// dragThreshold is in density-independent pixels.
inline constexpr input::touch::FlingTuning RmlFlingTuning{
    .dragThreshold = 10.0F,
    .anchor = input::touch::DragAnchor::LastMove,
    .speedWindow = input::touch::SpeedWindow::SinceLastScroll,
    .minSampleSeconds = 0.0F,
    .keptSpeed = 0.5F,
    .maxDragSpeed = std::numeric_limits<float>::infinity(),
    .maxRestSeconds = 0.08F,
    .minFlingSpeed = 300.0F,
    .maxFlingSpeed = 8000.0F,
    .decayPerSecond = 4.5F,
    .stopSpeed = 30.0F,
    .stopAtEdge = false,
};

inline constexpr std::array<std::string_view, 3> SelfDraggingTagPrefixes{"scrollbar", "slider",
                                                                         "selectbox"};
inline constexpr std::array<std::string_view, 3> SelfDraggingTags{"input", "select", "textarea"};

} // namespace dwe::ui
