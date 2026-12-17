#include "glyphs/GlyphCell.hpp"

namespace dwe::ui {
namespace {

constexpr char CellInk = '#';

} // namespace

std::optional<InkBox> inkBox(const GlyphCell& cell) {
  InkBox box{.top = cell.height(), .bottom = -1, .left = cell.width(), .right = -1};
  for (int y = 0; y < cell.height(); ++y) {
    for (int x = 0; x < cell.width(); ++x) {
      if (cell.at(x, y)) {
        box.top = std::min(box.top, y);
        box.bottom = std::max(box.bottom, y);
        box.left = std::min(box.left, x);
        box.right = std::max(box.right, x);
      }
    }
  }
  if (box.bottom < 0) {
    return std::nullopt;
  }
  return box;
}

void draw(GlyphCell& cell, Drawing drawing, int left, int top) {
  for (std::size_t y = 0; y < drawing.size(); ++y) {
    for (std::size_t x = 0; x < drawing[y].size(); ++x) {
      if (drawing[y][x] == CellInk) {
        cell.set(left + static_cast<int>(x), top + static_cast<int>(y));
      }
    }
  }
}

} // namespace dwe::ui
