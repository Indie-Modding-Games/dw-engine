#pragma once

namespace dwe::ui {

// Where the DS split puts a document, in pixels from the window's top.
struct Placement {
  int top = 0;
  int height = 0;
  int width = 0;
  bool inPanel = false;
  [[nodiscard]] bool operator==(const Placement&) const = default;
};

} // namespace dwe::ui
