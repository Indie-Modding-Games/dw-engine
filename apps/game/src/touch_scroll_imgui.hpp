#pragma once

namespace dwe::app::touch {

// Call inside a scrolling window (a child, a combo's popup) after its content, before End: lets a
// finger scroll it by dragging anywhere in it. A drag cancels the press on the item under the
// finger, so it does not count as a tap. `thresholdPx` is the drag threshold in pixels.
void scrollByDragging(float thresholdPx);

} // namespace dwe::app::touch
