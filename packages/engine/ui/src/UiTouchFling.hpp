#pragma once

#include <cstdint>
#include <memory>
#include <string_view>

namespace dwe::ui {

// What a finger's move did: nothing yet, started a drag, or went on with one.
enum class TouchDrag : std::uint8_t { None, Started, Continued };

// A list a finger scrolls, by its vertical offset in pixels.
class TouchScrollTarget {
public:
  TouchScrollTarget() = default;
  TouchScrollTarget(const TouchScrollTarget&) = delete;
  TouchScrollTarget& operator=(const TouchScrollTarget&) = delete;
  TouchScrollTarget(TouchScrollTarget&&) = delete;
  TouchScrollTarget& operator=(TouchScrollTarget&&) = delete;
  virtual ~TouchScrollTarget() = default;

  [[nodiscard]] virtual float offset() const = 0;
  [[nodiscard]] virtual float maxOffset() const = 0;
  virtual void scrollTo(float offset) = 0;
};

// A finger dragging a scrolled list and the fling after it, tuned for the menus
// (TouchScrollConstants.hpp; apps/docs/architecture/ui.md, «Touch drag scrolling»).
class TouchFling {
public:
  TouchFling();
  TouchFling(const TouchFling&) = delete;
  TouchFling& operator=(const TouchFling&) = delete;
  TouchFling(TouchFling&&) = delete;
  TouchFling& operator=(TouchFling&&) = delete;
  ~TouchFling();

  // A press at (x, y) on a list; the drag threshold grows with the pixels per dp.
  void press(TouchScrollTarget& target, float x, float y, float dpRatio, double now);
  TouchDrag move(TouchScrollTarget& target, float x, float y, double now);
  void release(double now);
  void coast(TouchScrollTarget& target, float seconds);
  void stopFling();
  void stop();
  [[nodiscard]] bool pressed() const;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

// Whether an element with this tag takes a finger's drag itself (a scrollbar, a slider, a text
// field), so the list round it does not scroll.
[[nodiscard]] bool dragsItself(std::string_view tag);

} // namespace dwe::ui
