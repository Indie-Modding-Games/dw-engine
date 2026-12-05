#pragma once

#include <algorithm>
#include <cstddef>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <vector>

namespace dwe::ui {

// One glyph's ink, cell-sized: row by row, true where there is ink.
class GlyphCell {
public:
  GlyphCell(int width, int height)
      : width_{width}, height_{height},
        ink_(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), false) {}

  [[nodiscard]] int width() const { return width_; }
  [[nodiscard]] int height() const { return height_; }
  [[nodiscard]] bool at(int x, int y) const {
    return x >= 0 && y >= 0 && x < width_ && y < height_ && ink_[index(x, y)];
  }
  void set(int x, int y, bool ink = true) {
    if (x >= 0 && y >= 0 && x < width_ && y < height_) {
      ink_[index(x, y)] = ink;
    }
  }
  [[nodiscard]] bool rowHasInk(int y) const {
    return std::ranges::any_of(std::views::iota(0, width_), [&](int x) { return at(x, y); });
  }
  [[nodiscard]] bool columnHasInk(int x) const {
    return std::ranges::any_of(std::views::iota(0, height_), [&](int y) { return at(x, y); });
  }
  [[nodiscard]] std::vector<bool> row(int y) const {
    const auto begin = ink_.begin() + static_cast<std::ptrdiff_t>(index(0, y));
    return {begin, begin + width_};
  }
  void setRow(int y, const std::vector<bool>& ink) {
    for (int x = 0; x < width_; ++x) {
      set(x, y, ink[static_cast<std::size_t>(x)]);
    }
  }

private:
  [[nodiscard]] std::size_t index(int x, int y) const {
    return (static_cast<std::size_t>(y) * static_cast<std::size_t>(width_)) +
           static_cast<std::size_t>(x);
  }

  int width_;
  int height_;
  std::vector<bool> ink_;
};

// The rows and columns a cell has ink in, or nothing for an empty cell.
struct InkBox {
  int top = 0;
  int bottom = 0;
  int left = 0;
  int right = 0;
};

[[nodiscard]] std::optional<InkBox> inkBox(const GlyphCell& cell);

// A small drawing in rows of '#' (ink) and '.'.
using Drawing = std::span<const std::string_view>;

void draw(GlyphCell& cell, Drawing drawing, int left, int top);

} // namespace dwe::ui
