#pragma once

namespace dwe::input::touch {

class ScrollTarget {
public:
  ScrollTarget() = default;
  ScrollTarget(const ScrollTarget&) = default;
  ScrollTarget(ScrollTarget&&) = default;
  ScrollTarget& operator=(const ScrollTarget&) = default;
  ScrollTarget& operator=(ScrollTarget&&) = default;
  virtual ~ScrollTarget() = default;

  [[nodiscard]] virtual float offset() const = 0;
  [[nodiscard]] virtual float maxOffset() const = 0;
  virtual void scrollTo(float offset) = 0;
};

} // namespace dwe::input::touch
