#pragma once

namespace dwe::app::touch {

// Inside a scrolling window, after its content and before End: a finger drags it from anywhere in
// it, and a drag cancels the press on the item under the finger.
void scrollByDragging(float thresholdPx);

} // namespace dwe::app::touch
